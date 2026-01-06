#!/bin/bash

PORT=8001

# Service Root
#curl -X GET --cacert ./server.crt "https://localhost:$PORT/redfish"
#curl -X GET --cacert ./server.crt "https://localhost:$PORT/redfish/"
#curl -X GET --cacert ./server.crt "https://localhost:$PORT/redfish/v1"
#curl -X GET --cacert ./server.crt "https://localhost:$PORT/redfish/v1/"
#curl -X GET --cacert ./server.crt "https://localhost:$PORT/redfish/v1/openapi.yaml"

curl -X GET --cacert ./server.crt "https://localhost:$PORT/redfish/v1/odata"


# Session
# False username/password
TOKEN=$(curl -s -X POST https://localhost:$PORT/redfish/v1/SessionService/Sessions \
--cacert ./server.crt \
-H "Content-Type: application/json" \
-d '{"UserName": "root", "Password": "root"}' -D - | grep -i X-Auth-Token | awk '{print $2}' | tr -d '\r\n')
echo " "
echo "Session Token: $TOKEN"
if [ "$TOKEN" != "" ]; then
    curl -X GET --cacert ./server.crt "https://localhost:$PORT/redfish/v1/SessionService/Sessions"
fi

# Correct admin username/password
TOKEN=$(curl -s -X POST https://localhost:$PORT/redfish/v1/SessionService/Sessions \
--cacert ./server.crt \
-H "Content-Type: application/json" \
-d '{"UserName": "nuvoton", "Password": "nuv0t0n"}' -D - | grep -i X-Auth-Token | awk '{print $2}' | tr -d '\r\n')

echo " "
echo "Session Token: $TOKEN"
if [ "$TOKEN" != "" ]; then
    curl -X GET --cacert ./server.crt -H "X-Auth-Token: $TOKEN"  "https://localhost:$PORT/redfish/v1/SessionService/Sessions"
    curl -X DELETE --cacert ./server.crt -H "X-Auth-Token: $TOKEN"  "https://localhost:$PORT/redfish/v1/SessionService/Sessions/0"
fi
