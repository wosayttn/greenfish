#ifndef __REDFISH_HOOKS_H
#define __REDFISH_HOOKS_H

#include "mongoose.h"
#include "jansson.h"
#include <stdio.h>
#include <unistd.h>

typedef int (*redfish_hook_fn_t)(struct mg_connection *c, struct mg_http_message *hm);

struct redfish_hook
{
    const char* uri;
    redfish_hook_fn_t handler;
};
typedef struct redfish_hook redfish_hook_t;

#define REDFISH_HOOK_EXPORT(_uri, _handler)                  \
    static const redfish_hook_t _rf_hook_##_handler = {      \
        .uri = _uri,                                        \
        .handler = _handler                                  \
    };                                                       \
    __attribute__((constructor))                             \
    static void _rf_hook_ctor_##_handler(void) {            \
        redfish_hook_register(&_rf_hook_##_handler);        \
    }

int redfish_hook_register(const redfish_hook_t *h);
const redfish_hook_t *redfish_hook_get_entries(void);
size_t redfish_hook_get_count(void);

#endif /* __REDFISH_HOOKS_H */
