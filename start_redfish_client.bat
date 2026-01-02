curl -k -D - -X POST "http://127.0.0.1:8001/redfish/v1/SessionService/Sessions" -H "Content-Type: application/json" -d "{\"UserName\": \"root\", \"Password\": \"root\"}"

pause
