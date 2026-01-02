#include "redfish_hook.h"

static const char *s_root_dir = "./public-rackmount1";
static const char *s_cert_file = "cert.pem";
static const char *s_key_file = "key.pem";


static void restful_fn(struct mg_connection *c, int ev, void *ev_data)
{
    if (ev == MG_EV_HTTP_MSG)
    {
        size_t i;
        struct mg_http_message *hm = (struct mg_http_message *) ev_data;
        const redfish_hook_t* hooks = redfish_hook_get_entries();
        size_t count = redfish_hook_get_count();

        /* Process dynamic resources. Call redfish hooks if uri is match. */
        for (i = 0; i < count; i++)
        {
            if (mg_match(hm->uri, mg_str(hooks[i].uri), NULL))
            {
                hooks[i].handler(c);
                return;
            }
        }

        /* Process redfish static resources */
        if (count==i)
        {
            char path[512];

            snprintf(path, sizeof(path), "%s%.*s", s_root_dir, (int) hm->uri.len, hm->uri.buf);

            if (path[strlen(path) - 1] == '/') {
                strncat(path, "index.json", sizeof(path) - strlen(path) - 1);
            } else if (access(path, F_OK) == -1) {
                strncat(path, "/index.json", sizeof(path) - strlen(path) - 1);
            }

            struct mg_http_serve_opts serve_opts = { .root_dir = s_root_dir };
            mg_http_serve_file(c, hm, path, &serve_opts);
        }
    }
}

int main(int argc, char* argv[])
{
  struct mg_mgr mgr;
  struct mg_connection *c;

  mg_mgr_init(&mgr);

  if (access(s_cert_file, F_OK) == 0 && access(s_key_file, F_OK) == 0)
  {
    struct mg_tls_opts tls_opts = {0};

    tls_opts.cert = mg_str(s_cert_file);
    tls_opts.key = mg_str(s_key_file);

    printf("Starting Redfish [HTTPS] on :8001\n");

    c = mg_http_listen(&mgr, "https://0.0.0.0:8001", restful_fn, &tls_opts);
  }
  else
  {
    printf("Starting Redfish [HTTP] on :8001 (Certificates not found)\n");

    c = mg_http_listen(&mgr, "http://0.0.0.0:8001", restful_fn, NULL);
  }

  if (c == NULL)
  {
    fprintf(stderr, "Error: Failed to listen on port 8001\n");

    return 1;
  }

  for (;;) mg_mgr_poll(&mgr, 1000);

  mg_mgr_free(&mgr);

  return 0;
}
