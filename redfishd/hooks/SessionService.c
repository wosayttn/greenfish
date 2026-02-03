#include "redfish_hook.h"

#define MAX_SESSIONS 16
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
        if (strncmp(g_sessions[i].token, token, TOKEN_LEN) == 0)
        {
            //MG_INFO(("[FOUND] idx=%d token=%s\n", i, g_sessions[i].token));
            return i;
        }
    }

    return -1;
}


static void reply_no_valid_session(redfish_hook_context_t *rf_ctx)
{
    json_t *err = json_object();

    json_object_set_new(err, "code", json_string("Base.1.0.NoValidSession"));
    json_object_set_new(err, "message", json_string("The session token provided is invalid or expired."));

    json_t *root = json_object();
    json_object_set_new(root, "error", err);

    char *body = json_dumps(root, JSON_INDENT(2) | JSON_PRESERVE_ORDER);
    json_decref(root);

    rf_ctx->resp_code = 401;
    rf_ctx->resp_body = body;
}

static void reply_session_not_found(redfish_hook_context_t *rf_ctx)
{
    json_t *err = json_object();
    json_object_set_new(err, "code", json_string("Base.1.0.ResourceMissingAtURI"));
    json_object_set_new(err, "message", json_string("Session not found."));

    json_t *root = json_object();
    json_object_set_new(root, "error", err);

    char *body = json_dumps(root, JSON_INDENT(2) | JSON_PRESERVE_ORDER);
    json_decref(root);

    rf_ctx->resp_code = 404;
    rf_ctx->resp_body = body;
}

static void reply_invalid_json(redfish_hook_context_t *rf_ctx)
{
    json_t *err = json_object();
    json_object_set_new(err, "code", json_string("Base.1.0.ResourceMissingAtURI"));
    json_object_set_new(err, "message", json_string("Invalid JSON body."));

    json_t *root = json_object();
    json_object_set_new(root, "error", err);

    rf_ctx->resp_body = json_dumps(root, JSON_INDENT(2) | JSON_PRESERVE_ORDER);
    json_decref(root);

    rf_ctx->resp_code = 400;
}

static void reply_invalid_account(redfish_hook_context_t *rf_ctx)
{
    json_t *err = json_object();
    json_object_set_new(err, "code", json_string("Base.1.0.ResourceMissingAtURI"));
    json_object_set_new(err, "message", json_string("Authentication failed."));

    json_t *root = json_object();
    json_object_set_new(root, "error", err);

    rf_ctx->resp_body = json_dumps(root, JSON_INDENT(2) | JSON_PRESERVE_ORDER);
    json_decref(root);

    rf_ctx->resp_code = 404;
}

bool session_auth(redfish_hook_context_t *rf_ctx)
{
    struct mg_http_message *hm = rf_ctx->hm;
    struct mg_str *hdr = mg_http_get_header(hm, "X-Auth-Token");
    if (!hdr && hdr->len > 0)
        goto fail_session_auth;

    if (session_lookup(hdr->buf) >= 0)
        return true;

fail_session_auth:

    reply_no_valid_session(rf_ctx);

    return false;
}

static int decode_basic_auth(struct mg_str auth,
                             char *user, size_t user_len,
                             char *pass, size_t pass_len)
{
    struct mg_str b64;
    char decoded[128];
    int decoded_len;
    char *colon;

    /* Authorization: Basic xxxx */
    if (!mg_match(auth, mg_str("Basic *"), &b64))
    {
        return -1;   // Not Basic auth
    }

    /* Base64 decode */
    decoded_len = mg_base64_decode(b64.buf, b64.len,
                                   decoded, sizeof(decoded));
    if (decoded_len <= 0)
    {
        return -2;   // Decode failed
    }

    decoded[decoded_len] = '\0';

    /* Split user:password */
    colon = strchr((char *)decoded, ':');
    if (!colon)
    {
        return -3;   // Invalid format
    }

    *colon = '\0';

    strncpy(user, (char *)decoded, user_len);
    strncpy(pass, colon + 1, pass_len);

    return 0;   // Success
}

static bool basic_auth(redfish_hook_context_t *rf_ctx)
{
    struct mg_http_message *hm = rf_ctx->hm;
    struct mg_str *p = mg_http_get_header(hm, "Authorization");
    if (!p)
        goto fail_basic_auth;

    struct mg_str auth = *p;
    if (auth.len > 0 && mg_match(auth, mg_str("Basic *"), NULL))
    {
        char username[128] = {0};
        char password[128] = {0};

        if (decode_basic_auth(auth, username, sizeof(username), password, sizeof(password)) == 0)
        {
            printf("username:%s\n", username);
            printf("password:%s\n", password);

            /* Authenticate user */
            if (strcmp(username, "nuvoton") != 0 ||
                    strcmp(password, "nuv0t0n") != 0)
            {
                reply_invalid_account(rf_ctx);
                return false;
            }
            else
            {
                return true;
            }
        }
    }

fail_basic_auth:

    reply_no_valid_session(rf_ctx);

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

static void session_create(redfish_hook_context_t *rf_ctx)
{
    struct mg_http_message *hm = rf_ctx->hm;
    char *username, *password;

    /* Parse JSON body */
    username = mg_json_get_str(hm->body, "$.UserName");
    password = mg_json_get_str(hm->body, "$.Password");
    if ((username == NULL) || (password == NULL))
    {
        reply_invalid_json(rf_ctx);
        return;
    }

    /* Authenticate user */
    if (strcmp(username, "nuvoton") != 0 ||
            strcmp(password, "nuv0t0n") != 0)
    {
        reply_invalid_account(rf_ctx);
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

        rf_ctx->resp_header = (char *)malloc(512);
        snprintf(rf_ctx->resp_header, 512,
                 "Content-Type: application/json\r\n"
                 "X-Auth-Token: %s\r\n"
                 "Location: /redfish/v1/SessionService/Sessions/%d\r\n"
                 "Connection: close\r\n",
                 g_sessions[idx].token, idx);

        rf_ctx->resp_code = 201;
        rf_ctx->resp_body = body;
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

        rf_ctx->resp_code = 401;
        rf_ctx->resp_body = body;
    }
}

static void session_delete(redfish_hook_context_t *rf_ctx)
{
    struct mg_http_message *hm = rf_ctx->hm;
    struct mg_str cap[1];

    if (mg_match(hm->uri, mg_str("/redfish/v1/SessionService/Sessions/*"), cap))
    {
        int id = atoi(cap[0].buf);
        if (id < 0 || id >= MAX_SESSIONS || !g_sessions[id].valid)
        {
            reply_session_not_found(rf_ctx);
            return;
        }

        /* invalidate session */
        g_sessions[id].valid = 0;
        g_sessions[id].token[0] = '\0';

        rf_ctx->resp_code = 204;
        rf_ctx->resp_body = NULL;
    }
    else
    {
        reply_session_not_found(rf_ctx);
    }
}

static void session_listall(redfish_hook_context_t *rf_ctx)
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

    rf_ctx->resp_code = 200;
    rf_ctx->resp_body = body;
}

static int SessionService_handler(redfish_hook_context_t *rf_ctx)
{
    switch (rf_ctx->req_method)
    {
    case evHTTP_GET:
        if (session_auth(rf_ctx))
        {
            /* List all active sessions. */
            session_listall(rf_ctx);
        }
        break;

    default:
        rf_ctx->resp_code = 405;
    }

    return 0;
}

static int SessionService_Sessions_handler(redfish_hook_context_t *rf_ctx)
{
    switch (rf_ctx->req_method)
    {
    case evHTTP_GET:
        if (session_auth(rf_ctx) || basic_auth(rf_ctx))
        {
            /* List all active sessions. */
            session_listall(rf_ctx);
        }
        break;

    case evHTTP_POST:
        /* Create a new Redfish session. */
        session_create(rf_ctx);
        break;

    default:
        rf_ctx->resp_code = 405;
    }

    return 0;
}

static int SessionService_Sessions_ID_handler(redfish_hook_context_t *rf_ctx)
{
    switch (rf_ctx->req_method)
    {
    case evHTTP_GET:
        if (session_auth(rf_ctx))
        {
            /* List all active sessions. */
            session_listall(rf_ctx);
        }
        break;

    case evHTTP_DELETE:
        if (session_auth(rf_ctx))
        {
            /* Delete a specific session. */
            session_delete(rf_ctx);
        }
        break;

    default:
        rf_ctx->resp_code = 405;
    }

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
