#include "redfish_hook.h"

#define MAX_HOOKS 256

static const redfish_hook_t *g_hooks[MAX_HOOKS];
static size_t g_hook_count = 0;

int redfish_hook_register(const redfish_hook_t *h)
{
    if (g_hook_count >= MAX_HOOKS) return -1;

    g_hooks[g_hook_count++] = h;

    printf("[%d] Registered Hook: %s\n", (int)g_hook_count, h->uri);

    return 0;
}

const redfish_hook_t *redfish_hook_get_entries(void)
{
    return g_hooks[0];
}

size_t redfish_hook_get_count(void)
{
  return g_hook_count;
}
