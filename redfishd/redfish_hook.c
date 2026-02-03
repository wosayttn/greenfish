#include "redfish_hook.h"

#define MAX_HOOKS 256

static const redfish_hook_t *g_hooks[MAX_HOOKS];
static size_t g_hook_count = 0;

int redfish_hook_register(const redfish_hook_t *hook)
{
    if (hook && g_hook_count < MAX_HOOKS)
    {
        g_hooks[g_hook_count] = hook;
        //printf("[%d, %p] Registered Hook: %s\n", (int)g_hook_count, g_hooks[g_hook_count], hook->uri);
        g_hook_count++;
    }

    return 0;
}

const redfish_hook_t *redfish_hook_get_instance(int idx)
{
    return g_hooks[idx];
}

size_t redfish_hook_get_count(void)
{
    return g_hook_count;
}
