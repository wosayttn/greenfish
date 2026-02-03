#include <signal.h>
#include <string.h>
#include <sys/stat.h>
#include "redfish_hook.h"

static int s_debug_level = MG_LL_INFO;
static const char *s_root_dir = "./public-oob";
static const char *s_listening_addr = "https://0.0.0.0:8001";

// Handle interrupts, like Ctrl-C
static int s_signo;
static void signal_handler(int signo)
{
    s_signo = signo;
}

static void dump_dynamic_uri(void)
{
    int i;
    size_t count = redfish_hook_get_count();

    /* Process dynamic resources. Call redfish hooks if uri is match. */
    for (i = 0; i < count; i++)
    {
        const redfish_hook_t *hook = redfish_hook_get_instance(i);

        printf("[%d, %p] Check Hook: %s\n", i, hook, (hook->uri) ? hook->uri : "(null)");
    }
}

static void http_reply_result(redfish_hook_context_t *rf_ctx)
{
    struct mg_connection *c = rf_ctx->conn;

    if (rf_ctx->resp_code > 0)
    {
        mg_http_reply(c, rf_ctx->resp_code,
                      (rf_ctx->resp_header != NULL) ? rf_ctx->resp_header :
                      "Content-Type: application/json\r\n"
                      "Connection: close\r\n",
                      "%s",
                      (rf_ctx->resp_body != NULL) ?  rf_ctx->resp_body : "");

        if (rf_ctx->resp_header != NULL)
        {
            free(rf_ctx->resp_header);
        }

        if (rf_ctx->resp_body != NULL)
        {
            free(rf_ctx->resp_body);
        }
    }
}

static int http_handle_dynamic(redfish_hook_context_t *rf_ctx)
{
    struct mg_http_message *hm = rf_ctx->hm;
    size_t i;
    size_t count = redfish_hook_get_count();

    /* Process dynamic resources. Call redfish hooks if uri is match. */
    for (i = 0; i < count; i++)
    {
        const redfish_hook_t *hook = redfish_hook_get_instance(i);

        if (mg_match(hm->uri, mg_str(hook->uri), NULL))
        {
            //printf("%s\n", hm->uri.buf);
            return hook->handler(rf_ctx);
        }
    }

    /* Not handle */
    return -1;
}


static int http_handle_static(redfish_hook_context_t *rf_ctx)
{
    static const char *index_files[] =
    {
        "index.json",
        "index.xml"
    };
#define INDEX_FILE_ARRAY_SIZE  (sizeof(index_files) / sizeof(const char *))

    struct mg_connection *c = rf_ctx->conn;
    struct mg_http_message *hm = rf_ctx->hm;

    if (rf_ctx->req_method == evHTTP_GET)
    {
        int i;
        char path[512];
        struct stat st;

        struct mg_str *odata = mg_http_get_header(hm, "OData-Version");
        if (odata && odata->len > 0 && strncmp(odata->buf, "4.0", 3)==0)
        {
            /* Append index files */
            for (i = 0; i < INDEX_FILE_ARRAY_SIZE; i++)
            {
                /* Build base path */
                snprintf(path, sizeof(path), "%s%.*s",
                         s_root_dir, (int) hm->uri.len, hm->uri.buf);

                size_t len = strlen(path);

                /* Ensure trailing slash */
                if (len == 0 || path[len - 1] != '/')
                {
                    strncat(path, "/", sizeof(path) - len - 1);
                }

                strncat(path, index_files[i], sizeof(path) - strlen(path) - 1);

                /* Check file exists and is regular file */
                if (stat(path, &st) == 0 && S_ISREG(st.st_mode))
                {
                    struct mg_http_serve_opts opts =
                    {
                        .root_dir = s_root_dir
                    };
                    mg_http_serve_file(c, hm, path, &opts);
                    rf_ctx->resp_code = 200;
                    break;
                }
            }
            if (i == INDEX_FILE_ARRAY_SIZE)
            {
                rf_ctx->resp_code = 404;
            }

        }
        else
        {
            rf_ctx->resp_code = 412;
        }
    }
    else
    {
        rf_ctx->resp_code = 405;
    }

    return 0;
}

static int http_get_method(struct mg_http_message *hm)
{
    if (mg_strcasecmp(hm->method, mg_str("GET")) == 0)
    {
        return evHTTP_GET;
    }
    else if (mg_strcasecmp(hm->method, mg_str("POST")) == 0)
    {
        return evHTTP_POST;
    }
    else if (mg_strcasecmp(hm->method, mg_str("PATCH")) == 0)
    {
        return evHTTP_PATCH;
    }
    else if (mg_strcasecmp(hm->method, mg_str("DELETE")) == 0)
    {
        return evHTTP_DELETE;
    }
    else if (mg_strcasecmp(hm->method, mg_str("HEAD")) == 0)
    {
        return evHTTP_HEAD;
    }

    return evHTTP_UNKNOWN;
}

static void restful_fn(struct mg_connection *c, int ev, void *ev_data)
{
    switch (ev)
    {
    case MG_EV_ACCEPT:
    {
        if (c->fn_data != NULL)
            mg_tls_init(c, (struct mg_tls_opts *)c->fn_data);
    }
    break;

    case MG_EV_HTTP_MSG:
    {
        redfish_hook_context_t rf_ctx;

        memset(&rf_ctx, 0, sizeof(rf_ctx));

        rf_ctx.conn = c;
        rf_ctx.hm = (struct mg_http_message *) ev_data;
        rf_ctx.req_method = http_get_method(rf_ctx.hm);

        //MG_INFO(("\n------------------------------\n%d %s\n------------------------------\n", rf_ctx.req_method, rf_ctx.hm->method.buf));
        if (rf_ctx.req_method == evHTTP_UNKNOWN)
        {
            rf_ctx.resp_code = 405;
            http_reply_result(&rf_ctx);
        }
        else if (http_handle_dynamic(&rf_ctx) == 0) /* Process dynamic resources. */
        {
            http_reply_result(&rf_ctx);
        }
        else if (http_handle_static(&rf_ctx) == 0) /* Process static resources. */
        {
            if (rf_ctx.resp_code != 200)
                http_reply_result(&rf_ctx);
        }
        else
        {
            MG_ERROR(("@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@ uri not handled @@@@@@@@@@@@@@@@@@@@@@@@@@@@@\n"));
            while (1);
        }

    }
    break;

    default:
        break;
    }
}

static char *read_file_to_string(const char *path)
{
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;

    fseek(fp, 0, SEEK_END);
    long size = ftell(fp);
    rewind(fp);

    char *buf = malloc(size + 1);
    if (!buf)
    {
        fclose(fp);
        return NULL;
    }

    if (fread(buf, 1, size, fp) != (size_t)size)
    {
        fclose(fp);
        free(buf);
        return NULL;
    }

    buf[size] = '\0';

    fclose(fp);
    return buf;
}

int main(int argc, char *argv[])
{
    struct mg_mgr mgr;
    struct mg_connection *c;

    dump_dynamic_uri();

    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    mg_log_set(s_debug_level);
    mg_mgr_init(&mgr);

#if MG_TLS
    struct mg_tls_opts tls_opts = {0};

    memset(&tls_opts, 0, sizeof(tls_opts));

    //tls_opts.ca = mg_str(read_file_to_string("./ca.crt"));
    tls_opts.cert = mg_str(read_file_to_string("./server.crt"));
    tls_opts.key = mg_str(read_file_to_string("./server.key"));

    c = mg_http_listen(&mgr, s_listening_addr, restful_fn, &tls_opts);
#else
    c = mg_http_listen(&mgr, s_listening_addr, restful_fn, NULL);
#endif

    if (c == NULL)
    {
        MG_ERROR(("Cannot listen on %s. Use http://ADDR:PORT or :PORT",
                  s_listening_addr));
        exit(EXIT_FAILURE);
    }

    // Start infinite event loop
    MG_INFO(("Mongoose version : v%s", MG_VERSION));
    MG_INFO(("Listening on     : %s", s_listening_addr));
    MG_INFO(("Web root         : %s", s_root_dir));

    while (s_signo == 0)
    {
        mg_mgr_poll(&mgr, 1000);
    }

    mg_mgr_free(&mgr);

    MG_INFO(("Exiting on signal %d", s_signo));

    return 0;
}
