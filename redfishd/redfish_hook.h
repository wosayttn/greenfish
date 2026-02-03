#ifndef __REDFISH_HOOKS_H
#define __REDFISH_HOOKS_H

#include "mongoose.h"
#include "jansson.h"
#include <stdio.h>
#include <unistd.h>

typedef enum
{
    evHTTP_UNKNOWN = -1,
    evHTTP_GET,
    evHTTP_POST,
    evHTTP_PATCH,
    evHTTP_DELETE,
    evHTTP_HEAD,
    evHTTP_CNT
} E_HTTP_METHOD;

struct redfish_hook_context
{
    struct mg_connection *conn;
    struct mg_http_message *hm;
    E_HTTP_METHOD req_method;

    E_HTTP_METHOD resp_code;
    char *resp_header;
    char *resp_body;
};
typedef struct redfish_hook_context redfish_hook_context_t;

typedef int (*redfish_hook_fn_t)(redfish_hook_context_t *rf_ctx);

struct redfish_hook
{
    const char *uri;
    redfish_hook_fn_t handler;
};
typedef struct redfish_hook redfish_hook_t;

#define REDFISH_HOOK_EXPORT(_uri, _handler)                 \
    static const redfish_hook_t _rf_hook_##_handler = {     \
        .uri = _uri,                                        \
        .handler = _handler                                 \
    };                                                      \
    __attribute__((constructor))                            \
    static void _rf_hook_ctor_##_handler(void) {            \
        redfish_hook_register(&_rf_hook_##_handler);        \
    }

int redfish_hook_register(const redfish_hook_t *h);
const redfish_hook_t *redfish_hook_get_instance(int idx);
size_t redfish_hook_get_count(void);

#endif /* __REDFISH_HOOKS_H */
