#include "redfish_hook.h"

// Get simulated CPU temperature
float get_nuc980_cpu_temp(void) {
    return 42.5;
}

// Get simulated on-board device temperature
float get_nuc980_board_temp(void) {
    return 35.2;
}

// Redfish Thermal Endpoint Handler
int redfish_thermal_handler(struct mg_connection *c,
                            struct mg_http_message *hm)
{
    // Construct root JSON object
    json_t *root = json_object();

    json_object_set_new(root, "@odata.id", json_string("/redfish/v1/Chassis/System"));
    json_object_set_new(root, "@odata.type", json_string("#Chassis.v1_15_0.Chassis"));
    json_object_set_new(root, "Id", json_string("System"));
    json_object_set_new(root, "Name", json_string("NUC980 Chassis"));

    // Thermal object
    json_t *thermal = json_object();
    json_object_set_new(root, "Thermal", thermal);

    json_t *temps = json_array();
    json_object_set_new(thermal, "Temperatures", temps);

    // CPU Temp
    json_t *cpu_temp = json_object();
    json_object_set_new(cpu_temp, "Name", json_string("CPU Temp"));
    json_object_set_new(cpu_temp, "ReadingCelsius", json_real(get_nuc980_cpu_temp()));
    json_t *cpu_status = json_object();
    json_object_set_new(cpu_status, "Health", json_string("OK"));
    json_object_set_new(cpu_status, "State", json_string("Enabled"));
    json_object_set_new(cpu_temp, "Status", cpu_status);
    json_array_append_new(temps, cpu_temp);

    // Board Temp
    json_t *board_temp = json_object();
    json_object_set_new(board_temp, "Name", json_string("Board Temp"));
    json_object_set_new(board_temp, "ReadingCelsius", json_real(get_nuc980_board_temp()));
    json_t *board_status = json_object();
    json_object_set_new(board_status, "Health", json_string("OK"));
    json_object_set_new(board_status, "State", json_string("Enabled"));
    json_object_set_new(board_temp, "Status", board_status);
    json_array_append_new(temps, board_temp);

    // 3. Output JSON string
    char *json_str = json_dumps(root, JSON_INDENT(2) | JSON_PRESERVE_ORDER);

    // 4. Response HTTP
    mg_http_reply(c, 200,
        "Content-Type: application/json\r\n"
        "OData-Version: 4.0\r\n",
        "%s", json_str);

    // 5. free memory/resources
    free(json_str);
    json_decref(root);

    return 0;
}

/* Register the handler */
REDFISH_HOOK_EXPORT("/redfish/v1/Chassis/System/Thermal", redfish_thermal_handler);
