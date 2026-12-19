/* Offline control server. Commands are queued for the runtime, which alone drives the servo. */
#include "gripper_web.h"
#include "app_config.h"
#include "esp_http_server.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/queue.h"
#include <stdio.h>
#include <string.h>
#include <inttypes.h>

static SemaphoreHandle_t mutex;
static QueueHandle_t commands;
static gripper_settings_t saved;
static gripper_state_t published_state;
static float published_position;
static float published_current_a;
static bool disable_pending;
static uint32_t token;
static httpd_handle_t server;
static const char *TAG = "web_setup";

static const char page[] =
"<!doctype html><meta name='viewport' content='width=device-width,initial-scale=1'><title>Gripper</title>"
"<style>body{background:#141820;color:#eee;font:17px sans-serif;max-width:600px;margin:24px auto;padding:16px}input,button{font:inherit;padding:10px;margin:6px}label{display:block}input{width:110px}pre{white-space:pre-wrap}.warn{color:#ffcf60}</style>"
"<h1>Gripper Wrist</h1><p class='warn'>This Wi-Fi network has no password: anyone who joins it can move the gripper.</p>"
"<pre id='status'>Connecting...</pre><div id='controls'></div><h2>Setup</h2><p>Turn servo power off to save. Open and closed are servo pulse widths; swap them if the gripper moves the wrong way. If the current stays above the trip level for 0.3 s, servo power is cut: while closing that means the fingers have gripped the object, and the worm holds it; while opening it is a fault. 0 turns the trip off.</p>"
"<label>Open pulse (us)<input id='open_us' type='number' min='500' max='2500'></label>"
"<label>Closed pulse (us)<input id='closed_us' type='number' min='500' max='2500'></label>"
"<label>Travel (ms)<input id='travel_ms' type='number' min='500' max='10000'></label>"
"<label>Trip (mA)<input id='trip_ma' type='number' min='0' max='5000'></label>"
"<label>LED brightness (0-25)<input id='brightness' type='number' min='0' max='25'></label>"
"<label>Buzzer enabled<input id='buzzer_enabled' type='checkbox'></label>"
"<button id='save'>Save settings</button><button id='defaults'>Restore defaults</button><p id='result'></p>"
""
"<script>let token='',busy=false;const keys=['open_us','closed_us','travel_ms','trip_ma','brightness','buzzer_enabled'];"
"async function request(path,body){let r=await fetch(path,{method:'POST',headers:{'Content-Type':'text/plain','X-Gripper-Token':token},body});let t=await r.text();if(!r.ok)throw Error(t);return t}"
"async function refresh(load){try{let r=await fetch('/status',{cache:'no-store'});if(!r.ok)throw Error('Status failed');let s=await r.json();token=s.token;document.getElementById('status').textContent='State: '+s.state+'\\nPosition: '+s.position+'% closed\\nCurrent: '+s.current_a.toFixed(2)+' A\\nClients: '+s.clients;if(load)keys.forEach(k=>{let e=document.getElementById(k);if(k==='buzzer_enabled')e.checked=!!s[k];else e.value=s[k]})}catch(e){document.getElementById('status').textContent=e.message}}"
"for(let c of ['enable','disable','grip','ungrip']){let b=document.createElement('button');b.textContent=c==='disable'?'DISABLE POWER':c;b.onclick=async()=>{try{document.getElementById('result').textContent=await request('/command',c)}catch(e){document.getElementById('result').textContent=e.message}};document.getElementById('controls').append(b)}"
"document.getElementById('save').onclick=async()=>{if(busy)return;let v=keys.map(k=>k==='buzzer_enabled'?(document.getElementById(k).checked?1:0):Number(document.getElementById(k).value));if(v.some(x=>!Number.isInteger(x))){alert('Whole numbers required');return}if(v[3]===0&&!confirm('This turns the over-current trip off. Save?'))return;busy=true;try{document.getElementById('result').textContent=await request('/settings',v.join(','))}catch(e){document.getElementById('result').textContent=e.message}finally{busy=false}};"
"document.getElementById('defaults').onclick=async()=>{if(!confirm('Restore and save defaults?'))return;try{document.getElementById('result').textContent=await request('/settings','defaults');await refresh(true)}catch(e){document.getElementById('result').textContent=e.message}};refresh(true);setInterval(()=>refresh(false),1000);</script>";

/* Send a bounded error response and preserve transport errors. */
static esp_err_t reject(httpd_req_t *req, const char *status, const char *message)
{
    esp_err_t result = httpd_resp_set_status(req, status);
    if (result != ESP_OK) { return result; }
    return httpd_resp_send(req, message, HTTPD_RESP_USE_STRLEN);
}

/* Restrict writes to page requests carrying a per-boot header, then receive one bounded body. */
static bool receive_body(httpd_req_t *req, char *body, size_t capacity)
{
    char received_token[16];
    char expected[16];
    (void)snprintf(expected, sizeof(expected), "%08" PRIx32, token);
    if ((httpd_req_get_hdr_value_str(req, "X-Gripper-Token", received_token, sizeof(received_token)) != ESP_OK) ||
        (strcmp(received_token, expected) != 0) || (req->content_len == 0U) ||
        (req->content_len >= capacity)) { return false; }
    size_t offset = 0;
    while (offset < req->content_len)
    {
        int count = httpd_req_recv(req, body + offset, req->content_len - offset);
        if (count <= 0) { return false; }
        offset += (size_t)count;
    }
    body[offset] = '\0';
    return strlen(body) == offset;
}

/* Serve only firmware-resident assets; no external dependencies. */
static esp_err_t index_get(httpd_req_t *req)
{
    esp_err_t result = httpd_resp_set_type(req, "text/html");
    if (result != ESP_OK) { return result; }
    return httpd_resp_send(req, page, sizeof(page) - 1U);
}

/* Snapshot state and setup under a bounded lock. */
static esp_err_t status_get(httpd_req_t *req)
{
    if (xSemaphoreTake(mutex, pdMS_TO_TICKS(50)) != pdTRUE) { return reject(req, "503 Service Unavailable", "Busy"); }
    gripper_settings_t settings = saved;
    gripper_state_t state = published_state;
    float position = published_position;
    float current_a = published_current_a;
    xSemaphoreGive(mutex);
    const char *name = "FAULT";
    switch (state)
    {
        case GRIPPER_OFF: name = "OFF"; break;
        case GRIPPER_IDLE: name = "READY"; break;
        case GRIPPER_MOVING: name = "CLOSING"; break;
        case GRIPPER_GRABBED: name = "GRABBED"; break;
        case GRIPPER_OPENING: name = "OPENING"; break;
        case GRIPPER_HOLDING: name = "GRABBED"; break;
        default: break;
    }
    wifi_sta_list_t clients;
    if (esp_wifi_ap_get_sta_list(&clients) != ESP_OK) { return reject(req, "503 Service Unavailable", "Wi-Fi status unavailable"); }
    char response[512];
    int count = snprintf(response, sizeof(response),
        "{\"token\":\"%08" PRIx32 "\",\"state\":\"%s\",\"position\":%d,\"current_a\":%.2f,\"clients\":%d,\"open_us\":%" PRIu32 ",\"closed_us\":%" PRIu32 ",\"travel_ms\":%" PRIu32 ",\"trip_ma\":%" PRIu32 ",\"brightness\":%" PRIu32 ",\"buzzer_enabled\":%" PRIu32 "}",
        token, name, (int)(position * 100.0f + 0.5f), (double)current_a, clients.num, settings.open_us, settings.closed_us, settings.travel_ms,
        settings.trip_ma, settings.brightness, settings.buzzer_enabled);
    if ((count < 0) || ((size_t)count >= sizeof(response))) { return ESP_FAIL; }
    esp_err_t result = httpd_resp_set_type(req, "application/json");
    if (result != ESP_OK) { return result; }
    result = httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    if (result != ESP_OK) { return result; }
    return httpd_resp_send(req, response, count);
}

/* Queue idempotent requests; disable bypasses queue capacity and clears stale work. */
static esp_err_t command_post(httpd_req_t *req)
{
    char body[APP_WEB_BODY_SIZE];
    if (!receive_body(req, body, sizeof(body))) { return reject(req, "400 Bad Request", "Invalid request/token"); }
    char command = 0;
    if (strcmp(body, "enable") == 0) { command = 'e'; }
    else if (strcmp(body, "disable") == 0) { command = 'd'; }
    else if (strcmp(body, "grip") == 0) { command = 'g'; }
    else if (strcmp(body, "ungrip") == 0) { command = 'r'; }
    else { return reject(req, "400 Bad Request", "Unknown command"); }
    if (xSemaphoreTake(mutex, pdMS_TO_TICKS(50)) != pdTRUE) { return reject(req, "503 Service Unavailable", "Busy"); }
    bool accepted = true;
    if (command == 'd') { disable_pending = true; }
    else if (disable_pending) { accepted = false; }
    else { accepted = xQueueSend(commands, &command, 0) == pdTRUE; }
    xSemaphoreGive(mutex);
    if (!accepted) { return reject(req, "503 Service Unavailable", "Command busy; not accepted"); }
    return reject(req, "202 Accepted", "Queued; check status for resulting state.");
}

/* Persist one versioned blob while unpowered; lock prevents concurrent enable consumption. */
static esp_err_t settings_post(httpd_req_t *req)
{
    char body[APP_WEB_BODY_SIZE];
    if (!receive_body(req, body, sizeof(body))) { return reject(req, "400 Bad Request", "Invalid request/token"); }
    gripper_settings_t candidate = gripper_settings_defaults();
    if (strcmp(body, "defaults") != 0)
    {
        /* Limit each decimal field before scanf conversion to avoid integer overflow. */
        size_t digits = 0;
        for (size_t index = 0; body[index] != '\0'; ++index)
        {
            if (body[index] == ',')
            {
                if (digits == 0U) { return reject(req, "400 Bad Request", "Empty setting"); }
                digits = 0;
            }
            else if ((body[index] >= '0') && (body[index] <= '9') && (digits < 5U)) { ++digits; }
            else { return reject(req, "400 Bad Request", "Invalid decimal setting"); }
        }
        if (digits == 0U) { return reject(req, "400 Bad Request", "Empty setting"); }
        unsigned int values[6];
        int consumed = 0;
        int count = sscanf(body, "%u,%u,%u,%u,%u,%u%n", &values[0], &values[1], &values[2], &values[3], &values[4], &values[5], &consumed);
        if ((count != 6) || (consumed < 0) || ((size_t)consumed != strlen(body)))
        { return reject(req, "400 Bad Request", "Expected six integer settings"); }
        candidate.open_us = values[0]; candidate.closed_us = values[1]; candidate.travel_ms = values[2];
        candidate.trip_ma = values[3]; candidate.brightness = values[4]; candidate.buzzer_enabled = values[5];
    }
    if (!gripper_settings_valid(&candidate)) { return reject(req, "400 Bad Request", "Settings out of range"); }
    if (xSemaphoreTake(mutex, pdMS_TO_TICKS(50)) != pdTRUE) { return reject(req, "503 Service Unavailable", "Busy"); }
    if ((published_state != GRIPPER_OFF) && (published_state != GRIPPER_FAULT) && (published_state != GRIPPER_HOLDING))
    {
        xSemaphoreGive(mutex);
        return reject(req, "409 Conflict", "Disable power before saving");
    }
    nvs_handle_t handle;
    esp_err_t result = nvs_open("gripper_setup", NVS_READWRITE, &handle);
    if (result == ESP_OK)
    {
        result = nvs_set_blob(handle, "settings", &candidate, sizeof(candidate));
        if (result == ESP_OK) { result = nvs_commit(handle); }
        nvs_close(handle);
    }
    if (result == ESP_OK) { saved = candidate; }
    xSemaphoreGive(mutex);
    if (result != ESP_OK) { return reject(req, "500 Internal Server Error", "Save failed; active settings unchanged"); }
    return httpd_resp_sendstr(req, "Saved.");
}

bool gripper_web_start(void)
{
    if (server != NULL) { return true; }
    mutex = xSemaphoreCreateMutex();
    commands = xQueueCreate(APP_WEB_QUEUE_DEPTH, sizeof(char));
    if ((mutex == NULL) || (commands == NULL)) { return false; }
    saved = gripper_settings_defaults();
    esp_err_t result = nvs_flash_init();
    if (result != ESP_OK) { ESP_LOGE(TAG, "NVS unavailable; no automatic erase: %s", esp_err_to_name(result)); return false; }
    nvs_handle_t handle;
    result = nvs_open("gripper_setup", NVS_READONLY, &handle);
    if (result == ESP_OK)
    {
        gripper_settings_t candidate;
        size_t size = sizeof(candidate);
        result = nvs_get_blob(handle, "settings", &candidate, &size);
        nvs_close(handle);
        if ((result == ESP_OK) && (size == sizeof(candidate)) && gripper_settings_valid(&candidate)) { saved = candidate; }
        else { ESP_LOGW(TAG, "Stored setup unavailable/invalid; safe candidate defaults loaded"); }
    }
    else if (result != ESP_ERR_NVS_NOT_FOUND) { ESP_LOGE(TAG, "NVS read error: %s", esp_err_to_name(result)); return false; }
    result = esp_netif_init();
    if (result != ESP_OK) { return false; }
    result = esp_event_loop_create_default();
    if ((result != ESP_OK) && (result != ESP_ERR_INVALID_STATE)) { return false; }
    if (esp_netif_create_default_wifi_ap() == NULL) { return false; }
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    if (esp_wifi_init(&init) != ESP_OK) { return false; }
    wifi_config_t config = {.ap = {.ssid = APP_WEB_SSID, .channel = 1, .max_connection = 4, .authmode = WIFI_AUTH_OPEN}};
    if ((esp_wifi_set_mode(WIFI_MODE_AP) != ESP_OK) ||
        (esp_wifi_set_config(WIFI_IF_AP, &config) != ESP_OK) || (esp_wifi_start() != ESP_OK)) { return false; }
    token = esp_random();
    httpd_config_t http = HTTPD_DEFAULT_CONFIG();
    http.stack_size = 8192;
    http.recv_wait_timeout = 2;
    if (httpd_start(&server, &http) != ESP_OK) { return false; }
    const httpd_uri_t routes[] = {
        {.uri = "/", .method = HTTP_GET, .handler = index_get},
        {.uri = "/status", .method = HTTP_GET, .handler = status_get},
        {.uri = "/command", .method = HTTP_POST, .handler = command_post},
        {.uri = "/settings", .method = HTTP_POST, .handler = settings_post},
    };
    for (size_t index = 0; index < sizeof(routes) / sizeof(routes[0]); ++index)
    {
        if (httpd_register_uri_handler(server, &routes[index]) != ESP_OK) { return false; }
    }
    ESP_LOGI(TAG, "Open AP %s; control page http://192.168.4.1", APP_WEB_SSID);
    return true;
}

char gripper_web_poll(gripper_state_t state, float position, float current_a, gripper_settings_t *settings)
{
    if ((server == NULL) || (settings == NULL)) { return 0; }
    if (xSemaphoreTake(mutex, 0) != pdTRUE) { return 0; }
    published_state = state;
    published_position = position;
    published_current_a = current_a;
    *settings = saved;
    char command = 0;
    if (disable_pending)
    {
        command = 'd'; disable_pending = false;
        if (xQueueReset(commands) != pdPASS) { ESP_LOGE(TAG, "Command reset failed"); }
    }
    else { (void)xQueueReceive(commands, &command, 0); }
    xSemaphoreGive(mutex);
    return command;
}
