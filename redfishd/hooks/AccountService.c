#include "redfish_hook.h"
#include "SessionService.h"

#define MAX_ACCOUNTS   4
#define ACCOUNT_LEN    32

typedef struct
{
    int  valid;
    char username[ACCOUNT_LEN + 1];
    char password[ACCOUNT_LEN + 1];
    char roleid[ACCOUNT_LEN + 1];
} redfish_account_t;
static redfish_account_t g_accounts[MAX_ACCOUNTS] = { 0 };

static int account_lookup(const char *username)
{
    if (!username || !*username) return -1;

    for (int i = 0; i < MAX_ACCOUNTS; i++)
    {
        if (strncmp(g_accounts[i].username, username, ACCOUNT_LEN) == 0)
        {
            MG_INFO(("[FOUND] idx=%d account=%s\n", i, g_accounts[i].username));
            return i;
        }
    }

    return -1;
}

static void reply_no_valid_account(redfish_hook_context_t *rf_ctx)
{
    json_t *err = json_object();

    json_object_set_new(err, "code", json_string("Base.1.0.NoValidAccount"));
    json_object_set_new(err, "message", json_string("The account token provided is invalid or expired."));

    json_t *root = json_object();
    json_object_set_new(root, "error", err);

    rf_ctx->resp_code = 401;
    rf_ctx->resp_body = json_dumps(root, JSON_INDENT(2) | JSON_PRESERVE_ORDER);
    json_decref(root);
}

static void reply_account_not_found(redfish_hook_context_t *rf_ctx)
{
    json_t *err = json_object();
    json_object_set_new(err, "code", json_string("Base.1.0.ResourceMissingAtURI"));
    json_object_set_new(err, "message", json_string("Account not found."));

    json_t *root = json_object();
    json_object_set_new(root, "error", err);

    rf_ctx->resp_body = json_dumps(root, JSON_INDENT(2) | JSON_PRESERVE_ORDER);
    json_decref(root);

    rf_ctx->resp_code = 404;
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

static void reply_username_exists(redfish_hook_context_t *rf_ctx)
{
    json_t *err = json_object();
    json_object_set_new(err, "code", json_string("USER_EXISTS"));
    json_object_set_new(err, "message", json_string("A resource with the same username already exists."));

    json_t *root = json_object();
    json_object_set_new(root, "error", err);

    rf_ctx->resp_body = json_dumps(root, JSON_INDENT(2) | JSON_PRESERVE_ORDER);
    json_decref(root);

    rf_ctx->resp_code = 400;
}

static void reply_no_account_slot(redfish_hook_context_t *rf_ctx)
{
    json_t *err = json_object();
    json_object_set_new(err, "code", json_string("Base.1.0.NoValidAccount"));
    json_object_set_new(err, "message", json_string("The account token provided is invalid or expired."));

    json_t *root = json_object();
    json_object_set_new(root, "error", err);

    rf_ctx->resp_body = json_dumps(root, JSON_INDENT(2) | JSON_PRESERVE_ORDER);
    json_decref(root);

    rf_ctx->resp_code = 401;
}

static void account_create(redfish_hook_context_t *rf_ctx)
{
    struct mg_http_message *hm = rf_ctx->hm;
    char *username, *password, *roleid;

    /* Parse JSON body */
    username = mg_json_get_str(hm->body, "$.UserName");
    password = mg_json_get_str(hm->body, "$.Password");
    roleid   = mg_json_get_str(hm->body, "$.RoleId");
    if ((username == NULL) || (password == NULL) || (roleid == NULL))
    {
        reply_invalid_json(rf_ctx);
        return;
    }

    /* Check if username already exists */
    if (account_lookup(username) >= 0)
    {
        reply_username_exists(rf_ctx);
        return; // exit after sending reply
    }

    /* Allocate account */
    int idx;
    for (idx = 0; idx < MAX_ACCOUNTS; idx++)
    {
        if (!g_accounts[idx].valid)
        {
            g_accounts[idx].valid = 1;

            strncpy(g_accounts[idx].username, username, sizeof(g_accounts[idx].username) - 1);
            g_accounts[idx].username[sizeof(g_accounts[idx].username) - 1] = '\0';

            strncpy(g_accounts[idx].password, password, sizeof(g_accounts[idx].password) - 1);
            g_accounts[idx].password[sizeof(g_accounts[idx].password) - 1] = '\0';

            strncpy(g_accounts[idx].roleid, roleid, sizeof(g_accounts[idx].roleid) - 1);
            g_accounts[idx].roleid[sizeof(g_accounts[idx].roleid) - 1] = '\0';

            break;
        }
    }

    if (idx < MAX_ACCOUNTS)
    {
        rf_ctx->resp_code = 204;
    }
    else
    {
        reply_no_account_slot(rf_ctx);
    }
}

static void account_delete(redfish_hook_context_t *rf_ctx)
{
    struct mg_http_message *hm = rf_ctx->hm;
    struct mg_str cap[1];

    if (mg_match(hm->uri, mg_str("/redfish/v1/AccountService/Accounts/*"), cap))
    {
        int id = atoi(cap[0].buf);
        if (id < 0 || id >= MAX_ACCOUNTS || !g_accounts[id].valid)
        {
            reply_account_not_found(rf_ctx);
            return;
        }

        /* invalidate account */
        g_accounts[id].valid = 0;
        g_accounts[id].username[0] = '\0';
        g_accounts[id].password[0] = '\0';
        g_accounts[id].roleid[0] = '\0';

        rf_ctx->resp_code = 204;
    }
    else
    {
        reply_account_not_found(rf_ctx);
    }
}

static void account_listall(redfish_hook_context_t *rf_ctx)
{
    char buf[256];
    json_t *root = json_object();
    json_t *members = json_array();

    int count = 0;

    /* Build Members array */
    for (int idx = 0; idx < MAX_ACCOUNTS; idx++)
    {
        if (!g_accounts[idx].valid)
            continue;

        json_t *m = json_object();

        snprintf(buf, sizeof(buf), "/redfish/v1/AccountService/Accounts/%d", idx);
        json_object_set_new(m, "@odata.id", json_string(buf));

        json_array_append_new(members, m);
        count++;
    }

    /* Root object */
    json_object_set_new(root, "@odata.id", json_string("/redfish/v1/AccountService/Accounts"));
    json_object_set_new(root, "@odata.type", json_string("#ManagerAccountCollection.ManagerAccountCollection"));
    json_object_set_new(root, "Members", members);
    json_object_set_new(root, "Members@odata.count", json_integer(count));

    /* Dump & reply */
    rf_ctx->resp_body = json_dumps(root, JSON_INDENT(2) | JSON_PRESERVE_ORDER);

    json_decref(root);

    rf_ctx->resp_code = 200;
}

static int AccountService_Accounts_handler(redfish_hook_context_t *rf_ctx)
{
    switch (rf_ctx->req_method)
    {
    case evHTTP_GET:
        if (session_auth(rf_ctx))
        {
            /* List all active accounts. */
            account_listall(rf_ctx);
        }
        break;

    case evHTTP_POST:
        if (session_auth(rf_ctx))
        {
            /* Create a new Redfish account. */
            account_create(rf_ctx);
        }
        break;

    default:
        rf_ctx->resp_code = 405;
    }

    return 0;
}

static int AccountService_Accounts_ID_handler(redfish_hook_context_t *rf_ctx)
{
    switch (rf_ctx->req_method)
    {
    case evHTTP_GET:
        if (session_auth(rf_ctx))
        {
            /* List all active accounts. */
            account_listall(rf_ctx);
        }
        break;

    case evHTTP_PATCH:
        if (session_auth(rf_ctx))
        {
            /* Delete a specific account. */
            account_delete(rf_ctx);
        }
        break;

    case evHTTP_DELETE:
        if (session_auth(rf_ctx))
        {
            /* Delete a specific account. */
            account_delete(rf_ctx);
        }
        break;

    default:
        rf_ctx->resp_code = 405;
    }

    return 0;
}


/* Register the handlers */
/*
  GET   /redfish/v1/AccountService/Accounts  Get list of user roles
  POST  /redfish/v1/AccountService/Accounts  Create a new Redfish account
*/
REDFISH_HOOK_EXPORT("/redfish/v1/AccountService/Accounts", AccountService_Accounts_handler);

/*
  GET     /redfish/v1/AccountService/Accounts/{AccountId}  Get a specific account
  PATCH   /redfish/v1/AccountService/Accounts/{AccountId}  Get a specific account
  DELETE  /redfish/v1/AccountService/Accounts/{AccountId}  Update a specific account
*/
/* ? match single char */
REDFISH_HOOK_EXPORT("/redfish/v1/AccountService/Accounts/?", AccountService_Accounts_ID_handler);


