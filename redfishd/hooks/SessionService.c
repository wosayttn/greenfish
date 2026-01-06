#include "redfish_hook.h"

#define MAX_SESSIONS 2
#define TOKEN_LEN    64

typedef struct
{
    int valid;
    char token[TOKEN_LEN + 1];
} redfish_session_t;
static redfish_session_t g_sessions[MAX_SESSIONS] = {0};

static int session_lookup(const char *token)
{
    if (!token || !*token) return -1;

    for (int i = 0; i < MAX_SESSIONS; i++)
    {
        if (!g_sessions[i].valid) continue;
        if (strncmp(g_sessions[i].token, token, TOKEN_LEN) == 0) {
            MG_INFO(("[FOUND] idx=%d token=%s\n", i, g_sessions[i].token));
            return i;
        }
    }

    return -1;
}


static void reply_no_valid_session(struct mg_connection *c)
{
    json_t *err = json_object();

    json_object_set_new(err, "code", json_string("Base.1.0.NoValidSession"));
    json_object_set_new(err, "message", json_string("The session token provided is invalid or expired."));

    json_t *root = json_object();
    json_object_set_new(root, "error", err);

    char *body = json_dumps(root, JSON_INDENT(2) | JSON_PRESERVE_ORDER);
    json_decref(root);

    mg_http_reply(c, 401,
        "Content-Type: application/json\r\n"
        "Connection: close\r\n",
        "%s", body);

    free(body);
}

static void reply_session_not_found(struct mg_connection *c)
{
    json_t *err = json_object();
    json_object_set_new(err, "code", json_string("Base.1.0.ResourceMissingAtURI"));
    json_object_set_new(err, "message", json_string("Session not found."));

    json_t *root = json_object();
    json_object_set_new(root, "error", err);

    char *body = json_dumps(root, JSON_INDENT(2) | JSON_PRESERVE_ORDER);
    json_decref(root);

    mg_http_reply(c, 404,
        "Content-Type: application/json\r\n"
        "Connection: close\r\n",
        "%s", body);

    free(body);
}

bool session_auth(struct mg_connection *c, struct mg_http_message *hm)
{
  struct mg_str *hdr = mg_http_get_header(hm, "X-Auth-Token");
  if (!hdr)
    goto fail_session_auth;

  if (session_lookup(hdr->buf) >= 0)
      return true;

fail_session_auth:

  reply_no_valid_session(c);

  return false;
}

static void session_gentoken(char *buf, size_t len)
{
    static const char *hex = "0123456789abcdef";
    for (size_t i = 0; i < len; i++)
    {
        buf[i] = hex[rand() % 16];
    }

    buf[len] = '\0';
}

static void session_create(struct mg_connection *c,
                           struct mg_http_message *hm)
{
    char *username, *password;

    /* Parse JSON body */
    username = mg_json_get_str(hm->body, "$.UserName");
    password = mg_json_get_str(hm->body, "$.Password");
    if ((username == NULL) || (password == NULL))
    {
        mg_http_reply(c, 400, "", "{ \"error\": \"Invalid JSON body\" }");
        return;
    }

    /* Authenticate user */
    if (strcmp(username, "nuvoton") != 0 ||
        strcmp(password, "nuv0t0n") != 0)
    {
        mg_http_reply(c, 401, "",
                    "{ \"error\": \"Authentication failed\" }");
        return;
    }

    /* Allocate session */
    int idx;
    for (idx = 0; idx < MAX_SESSIONS; idx++)
    {
        if (!g_sessions[idx].valid)
        {
            g_sessions[idx].valid = 1;
            session_gentoken(g_sessions[idx].token, TOKEN_LEN);

            break;
        }
    }

    if (idx < MAX_SESSIONS)
    {
        char buf[256];
        json_t *root = json_object();

        /* Build JSON body */
        snprintf(buf, sizeof(buf), "/redfish/v1/SessionService/Sessions/%d", idx);
        json_object_set_new(root, "@odata.id", json_string(buf));

        snprintf(buf, sizeof(buf), "%d", idx);
        json_object_set_new(root, "Id", json_string(buf));

        json_object_set_new(root, "Name", json_string("User Session"));

        /* Dump JSON to string */
        char *body = json_dumps(root, JSON_INDENT(2) | JSON_PRESERVE_ORDER);

        json_decref(root);

        snprintf(buf, sizeof(buf),
            "Content-Type: application/json\r\n"
            "X-Auth-Token: %s\r\n"
            "Location: /redfish/v1/SessionService/Sessions/%d\r\n"
            "Connection: close\r\n",
            g_sessions[idx].token, idx);

        /* HTTP reply */
        mg_http_reply(c, 201, buf, "%s", body);

        free(body);
    }
    else
    {
        json_t *err = json_object();

        json_object_set_new(err, "code", json_string("Base.1.0.NoValidSession"));
        json_object_set_new(err, "message", json_string("The session token provided is invalid or expired."));

        json_t *root = json_object();
        json_object_set_new(root, "error", err);

        char *body = json_dumps(root, JSON_INDENT(2) | JSON_PRESERVE_ORDER);
        json_decref(root);

        mg_http_reply(c, 401,
            "Content-Type: application/json\r\n"
            "Connection: close\r\n",
            "%s", body);

        free(body);
    }
}

static void session_delete(struct mg_connection *c,
                           struct mg_http_message *hm)
{
    struct mg_str cap[1];

    if (mg_match(hm->uri, mg_str("/redfish/v1/SessionService/Sessions/*"), cap))
    {
        int id = atoi(cap[0].buf);
        if (id < 0 || id >= MAX_SESSIONS || !g_sessions[id].valid)
        {
            reply_session_not_found(c);
            return;
        }

        /* invalidate session */
        g_sessions[id].valid = 0;
        g_sessions[id].token[0] = '\0';

        mg_http_reply(c, 204,
            "Connection: close\r\n",
            "");
    }
    else
    {
        reply_session_not_found(c);
    }
}

static void session_listall(struct mg_connection *c,
                           struct mg_http_message *hm)
{
    char buf[256];
    json_t *root = json_object();
    json_t *members = json_array();

    int count = 0;

    /* Build Members array */
    for (int idx = 0; idx < MAX_SESSIONS; idx++)
    {
        if (!g_sessions[idx].valid)
            continue;

        json_t *m = json_object();
        snprintf(buf, sizeof(buf), "/redfish/v1/SessionService/Sessions/%d", idx);
        json_object_set_new(m, "@odata.id", json_string(buf));

        json_array_append_new(members, m);
        count++;
    }

    /* Root object */
    json_object_set_new(root, "@odata.id", json_string("/redfish/v1/SessionService/Sessions"));
    json_object_set_new(root, "@odata.type", json_string("#SessionCollection.SessionCollection"));
    json_object_set_new(root, "Name", json_string("Session Collection"));
    json_object_set_new(root, "Members", members);
    json_object_set_new(root, "Members@odata.count", json_integer(count));

    /* Dump & reply */
    char *body = json_dumps(root, JSON_INDENT(2) | JSON_PRESERVE_ORDER);

    json_decref(root);

    mg_http_reply(c, 200,
        "Content-Type: application/json\r\n"
        "Connection: close\r\n",
        "%s", body);

    free(body);
}

static int SessionService_handler(struct mg_connection *c,
                                   struct mg_http_message *hm)
{
    if ( mg_strcasecmp(hm->method, mg_str("GET")) == 0 )
    {
        if (session_auth(c, hm))
        {
            /* List all active sessions. */
            session_listall(c, hm);
        }
    }
    else
        return -1;

    return 0;
}

static int SessionService_Sessions_handler(struct mg_connection *c,
                                   struct mg_http_message *hm)
{
    if ( mg_strcasecmp(hm->method, mg_str("GET")) == 0 )
    {
        if (session_auth(c, hm))
        {
            /* List all active sessions. */
            session_listall(c, hm);
        }
    }
    else if ( mg_strcasecmp(hm->method, mg_str("POST")) == 0 )
    {
        /* Create a new Redfish session. */
        session_create(c, hm);
    }
    else
        return -1;

    return 0;
}

static int SessionService_Sessions_ID_handler(struct mg_connection *c,
                                   struct mg_http_message *hm)
{
    if ( mg_strcasecmp(hm->method, mg_str("GET")) == 0 )
    {
        if (session_auth(c, hm))
        {
            /* List all active sessions. */
            session_listall(c, hm);
        }
    }
    else if ( mg_strcasecmp(hm->method, mg_str("DELETE")) == 0 )
    {
        if (session_auth(c, hm))
        {
            /* Delete a specific session. */
            session_delete(c, hm);
        }
    }
    else
        return -1;

    return 0;
}

/* Register the handlers */
/*
  GET   /redfish/v1/SessionService   Get SessionService information
*/
REDFISH_HOOK_EXPORT("/redfish/v1/SessionService", SessionService_handler);

/*
  GET   /redfish/v1/SessionService/Sessions  List all active sessions
  POST  /redfish/v1/SessionService/Sessions  Create a new Redfish session
*/
REDFISH_HOOK_EXPORT("/redfish/v1/SessionService/Sessions", SessionService_Sessions_handler);

/*
  GET     /redfish/v1/SessionService/Sessions/{SessionId}  Get a specific session
  DELETE  /redfish/v1/SessionService/Sessions/{SessionId}  Delete a specific session
*/
/* ? match single char */
REDFISH_HOOK_EXPORT("/redfish/v1/SessionService/Sessions/?", SessionService_Sessions_ID_handler);
