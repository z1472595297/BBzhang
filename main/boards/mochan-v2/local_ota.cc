#include "local_ota.h"

#include <esp_http_server.h>
#include <esp_log.h>
#include <esp_netif.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <lvgl.h>
#include <esp_lvgl_port.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#define TAG "LocalOta"
#define OTA_IDLE_TIMEOUT_US (5LL * 60 * 1000000)

static httpd_handle_t s_server = nullptr;
static esp_timer_handle_t s_timer = nullptr;
static lv_obj_t* s_overlay = nullptr;
static lv_obj_t* s_progress = nullptr;
static bool s_uploading = false;
static esp_ota_handle_t s_ota_handle = 0;
static const esp_partition_t* s_partition = nullptr;
static int s_total = 0;
static int s_received = 0;
// Assets upload state (writes the "assets" partition directly).
static const esp_partition_t* s_assets_partition = nullptr;
static int s_assets_erased = 0;  // bytes erased so far (4KB sectors)

static const char kUploadPage[] =
    "<!DOCTYPE html><html><head><meta charset=utf-8>"
    "<meta name=viewport content='width=device-width,initial-scale=1'>"
    "<title>Wall-E OTA</title></head><body>"
    "<h3>Wall-E 刷程序</h3>"
    "<p>选择 app 固件文件（.bin，最大 2.94MB），点上传。升级中不要断电、不要切换应用。</p>"
    "<input type=file id=f accept=.bin><br><br>"
    "<button id=b>上传程序</button>"
    "<h3>Wall-E 刷素材</h3>"
    "<p>选择素材包文件（assets 镜像 .bin，最大 2MB），点上传。刷素材中不要断电、不要切换应用；"
    "中断只会损坏素材，不影响程序，重新刷一次即可。</p>"
    "<input type=file id=fa accept=.bin><br><br>"
    "<button id=ba>上传素材</button>"
    "<p id=s></p><progress id=p value=0 max=100 style='width:100%'></progress>"
    "<script>"
    "function up(fid,base,max,label){"
    "var f=document.getElementById(fid).files[0];"
    "var s=document.getElementById('s');var p=document.getElementById('p');"
    "if(!f){s.textContent='先选择文件';return;}"
    "if(f.size>max){s.textContent='文件太大，不是'+label+'包';return;}"
    "fetch(base+'/begin?size='+f.size,{method:'POST'}).then(function(r){"
    "if(!r.ok){s.textContent='设备拒绝：文件大小不对';return;}"
    "var x=new XMLHttpRequest();"
    "x.open('POST',base+'/chunk?offset=0');"
    "x.upload.onprogress=function(e){"
    "if(e.lengthComputable){var pct=Math.round(e.loaded*100/e.total);p.value=pct;"
    "s.textContent='上传中 '+pct+'%（'+Math.round(e.loaded/1024)+'KB/'+Math.round(e.total/1024)+'KB）';}};"
    "x.onload=function(){try{var j=JSON.parse(x.responseText);"
    "if(j.done){p.value=100;s.textContent='刷写成功，设备正在重启';}"
    "else s.textContent='上传未完成，已收 '+j.offset+' 字节';}"
    "catch(e){s.textContent=x.responseText;}};"
    "x.onerror=function(){s.textContent='上传中断，请重新上传';};"
    "x.send(f);"
    "}).catch(function(){s.textContent='连接设备失败';});}"
    "document.getElementById('b').onclick=function(){up('f','/ota',3080192,' app 固件');};"
    "document.getElementById('ba').onclick=function(){up('fa','/assets',2097152,'素材');};"
    "</script></body></html>";

static std::string GetStaIp() {
    esp_netif_t* netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    esp_netif_ip_info_t info{};
    if (netif != nullptr && esp_netif_get_ip_info(netif, &info) == ESP_OK &&
        info.ip.addr != 0) {
        char buf[16];
        snprintf(buf, sizeof(buf), IPSTR, IP2STR(&info.ip));
        return buf;
    }
    return "";
}

static void ShowOverlay(const std::string& url) {
    if (!lvgl_port_lock(1000)) {
        return;
    }
    if (s_overlay != nullptr) {
        lv_obj_delete(s_overlay);
    }
    s_overlay = lv_obj_create(lv_screen_active());
    lv_obj_set_size(s_overlay, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(s_overlay, lv_color_black(), 0);
    lv_obj_set_style_border_width(s_overlay, 0, 0);
    lv_obj_set_flex_flow(s_overlay, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(s_overlay, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);

    lv_obj_t* title = lv_label_create(s_overlay);
    lv_label_set_text(title, "OTA升级");
    lv_obj_set_style_text_color(title, lv_color_white(), 0);

    lv_obj_t* addr = lv_label_create(s_overlay);
    lv_label_set_text(addr, url.c_str());
    lv_obj_set_style_text_color(addr, lv_color_white(), 0);

    s_progress = lv_label_create(s_overlay);
    lv_label_set_text(s_progress, "等待上传");
    lv_obj_set_style_text_color(s_progress, lv_color_white(), 0);

    lvgl_port_unlock();
}

static void HideOverlay() {
    if (!lvgl_port_lock(1000)) {
        return;
    }
    if (s_overlay != nullptr) {
        lv_obj_delete(s_overlay);
        s_overlay = nullptr;
        s_progress = nullptr;
    }
    lvgl_port_unlock();
}

static void ShowProgress(const char* text) {
    if (!lvgl_port_lock(100)) {
        return;
    }
    if (s_progress != nullptr) {
        lv_label_set_text(s_progress, text);
    }
    lvgl_port_unlock();
}

static void ResetOtaState();

static void StopLocalOta() {
    ResetOtaState();
    if (s_timer != nullptr) {
        esp_timer_stop(s_timer);
    }
    if (s_server != nullptr) {
        httpd_stop(s_server);
        s_server = nullptr;
    }
    HideOverlay();
    esp_wifi_set_ps(WIFI_PS_MIN_MODEM);
    ESP_LOGI(TAG, "Local OTA stopped");
}

static void IdleTimeout(void*) {
    if (!s_uploading) {
        ESP_LOGI(TAG, "Local OTA idle timeout");
        StopLocalOta();
    }
}

static esp_err_t IndexHandler(httpd_req_t* req) {
    // Once the upload page is opened, cancel the idle timeout.
    if (s_timer != nullptr) {
        esp_timer_stop(s_timer);
    }
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    return httpd_resp_send(req, kUploadPage, HTTPD_RESP_USE_STRLEN);
}

static int QueryInt(httpd_req_t* req, const char* key, int fallback) {
    char query[64];
    if (httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK) {
        return fallback;
    }
    char value[24];
    if (httpd_query_key_value(query, key, value, sizeof(value)) != ESP_OK) {
        return fallback;
    }
    return atoi(value);
}

static esp_err_t SendStatus(httpd_req_t* req, bool done) {
    char body[96];
    snprintf(body, sizeof(body), "{\"offset\":%d,\"size\":%d,\"done\":%s}",
             s_received, s_total, done ? "true" : "false");
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_send(req, body, HTTPD_RESP_USE_STRLEN);
}

static void ResetOtaState() {
    if (s_ota_handle != 0) {
        esp_ota_abort(s_ota_handle);
        s_ota_handle = 0;
    }
    s_partition = nullptr;
    s_assets_partition = nullptr;
    s_assets_erased = 0;
    s_total = 0;
    s_received = 0;
    s_uploading = false;
}

static esp_err_t BeginHandler(httpd_req_t* req) {
    int size = QueryInt(req, "size", 0);
    const esp_partition_t* partition = esp_ota_get_next_update_partition(nullptr);
    if (partition == nullptr || size <= 0 ||
        size > static_cast<int>(partition->size)) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "bad firmware size");
        return ESP_FAIL;
    }
    ResetOtaState();
    esp_err_t err = esp_ota_begin(partition, size, &s_ota_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_ota_begin failed: %s", esp_err_to_name(err));
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "ota begin failed");
        return ESP_FAIL;
    }
    s_partition = partition;
    s_total = size;
    s_received = 0;
    s_uploading = true;
    ShowProgress("接收中 0%");
    ESP_LOGI(TAG, "OTA begin, size=%d", size);
    return SendStatus(req, false);
}

static esp_err_t StatusHandler(httpd_req_t* req) {
    return SendStatus(req, false);
}

static esp_err_t ChunkHandler(httpd_req_t* req) {
    int offset = QueryInt(req, "offset", -1);
    if (s_ota_handle == 0 || offset != s_received || req->content_len <= 0 ||
        s_received + req->content_len > s_total) {
        // Tell the page where to resume from.
        return SendStatus(req, false);
    }
    static char buf[16384];
    int remaining = req->content_len;
    while (remaining > 0) {
        int received = httpd_req_recv(
            req, buf, remaining < (int)sizeof(buf) ? remaining : (int)sizeof(buf));
        if (received <= 0) {
            ESP_LOGW(TAG, "chunk recv failed at %d/%d, waiting resume",
                     s_received, s_total);
            return ESP_FAIL;
        }
        if (esp_ota_write(s_ota_handle, buf, received) != ESP_OK) {
            ShowProgress("升级失败：写入错误");
            ResetOtaState();
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "ota write failed");
            return ESP_FAIL;
        }
        remaining -= received;
        s_received += received;
        int pct_now = s_total > 0 ? s_received * 100 / s_total : 0;
        static int last_pct = -1;
        if (pct_now != last_pct) {
            last_pct = pct_now;
            char text[48];
            snprintf(text, sizeof(text), "接收中 %d%% %dKB/%dKB", pct_now,
                     s_received / 1024, s_total / 1024);
            ShowProgress(text);
        }
    }
    int pct = s_total > 0 ? s_received * 100 / s_total : 0;
    char text[32];
    snprintf(text, sizeof(text), "接收中 %d%%", pct);
    ShowProgress(text);
    ESP_LOGI(TAG, "OTA chunk ok, %d/%d", s_received, s_total);

    if (s_received < s_total) {
        return SendStatus(req, false);
    }
    ShowProgress("校验中");
    esp_err_t err = esp_ota_end(s_ota_handle);
    s_ota_handle = 0;
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_ota_end failed: %s", esp_err_to_name(err));
        ShowProgress("升级失败：文件无效");
        ResetOtaState();
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "firmware invalid");
        return ESP_FAIL;
    }
    err = esp_ota_set_boot_partition(s_partition);
    if (err != ESP_OK) {
        ShowProgress("升级失败：切换分区错误");
        ResetOtaState();
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "set boot failed");
        return ESP_FAIL;
    }
    ShowProgress("升级成功，正在重启");
    SendStatus(req, true);
    ESP_LOGI(TAG, "OTA done, rebooting");
    vTaskDelay(pdMS_TO_TICKS(1000));
    esp_restart();
    return ESP_OK;
}


static esp_err_t AssetsBeginHandler(httpd_req_t* req) {
    int size = QueryInt(req, "size", 0);
    const esp_partition_t* partition = esp_partition_find_first(
        ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "assets");
    if (partition == nullptr || size <= 0 || size > 2097152 ||
        size > static_cast<int>(partition->size)) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "bad assets size");
        return ESP_FAIL;
    }
    ResetOtaState();
    s_assets_partition = partition;
    s_assets_erased = 0;
    s_total = size;
    s_received = 0;
    s_uploading = true;
    ShowProgress("接收素材 0%");
    ESP_LOGI(TAG, "Assets begin, size=%d", size);
    return SendStatus(req, false);
}

static esp_err_t AssetsChunkHandler(httpd_req_t* req) {
    int offset = QueryInt(req, "offset", -1);
    if (s_assets_partition == nullptr || offset != s_received ||
        req->content_len <= 0 || s_received + req->content_len > s_total) {
        return SendStatus(req, false);
    }
    static char buf[16384];
    int remaining = req->content_len;
    while (remaining > 0) {
        int received = httpd_req_recv(
            req, buf, remaining < (int)sizeof(buf) ? remaining : (int)sizeof(buf));
        if (received <= 0) {
            ESP_LOGW(TAG, "assets chunk recv failed at %d/%d", s_received, s_total);
            return ESP_FAIL;
        }
        // Erase 4KB sectors on demand ahead of the write position so the
        // upload never stalls on a full-partition erase.
        int write_end = s_received + received;
        int erase_to = (write_end + 4095) & ~4095;
        if (erase_to > s_assets_erased) {
            if (esp_partition_erase_range(s_assets_partition, s_assets_erased,
                                          erase_to - s_assets_erased) != ESP_OK) {
                ShowProgress("刷素材失败：擦除错误");
                ResetOtaState();
                httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,
                                    "assets erase failed");
                return ESP_FAIL;
            }
            s_assets_erased = erase_to;
        }
        if (esp_partition_write(s_assets_partition, s_received, buf, received) !=
            ESP_OK) {
            ShowProgress("刷素材失败：写入错误");
            ResetOtaState();
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,
                                "assets write failed");
            return ESP_FAIL;
        }
        remaining -= received;
        s_received += received;
        int pct_now = s_total > 0 ? s_received * 100 / s_total : 0;
        static int last_pct = -1;
        if (pct_now != last_pct) {
            last_pct = pct_now;
            char text[56];
            snprintf(text, sizeof(text), "接收素材 %d%% %dKB/%dKB", pct_now,
                     s_received / 1024, s_total / 1024);
            ShowProgress(text);
        }
    }
    ESP_LOGI(TAG, "Assets chunk ok, %d/%d", s_received, s_total);
    if (s_received < s_total) {
        return SendStatus(req, false);
    }
    ShowProgress("素材刷写成功，正在重启");
    SendStatus(req, true);
    ESP_LOGI(TAG, "Assets done, rebooting");
    vTaskDelay(pdMS_TO_TICKS(1000));
    esp_restart();
    return ESP_OK;
}

void ToggleLocalOta() {
    if (s_server != nullptr) {
        StopLocalOta();
        return;
    }

    std::string ip = GetStaIp();
    if (ip.empty()) {
        ESP_LOGW(TAG, "No Wi-Fi IP yet, cannot start local OTA");
        return;
    }

    // Disable Wi-Fi power save during OTA, otherwise transfers crawl.
    esp_wifi_set_ps(WIFI_PS_NONE);
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.stack_size = 8192;
    config.recv_wait_timeout = 30;
    config.send_wait_timeout = 30;
    if (httpd_start(&s_server, &config) != ESP_OK) {
        ESP_LOGE(TAG, "httpd_start failed");
        s_server = nullptr;
        return;
    }
    httpd_uri_t index_uri = {.uri = "/",
                             .method = HTTP_GET,
                             .handler = IndexHandler,
                             .user_ctx = nullptr};
    httpd_uri_t begin_uri = {.uri = "/ota/begin",
                             .method = HTTP_POST,
                             .handler = BeginHandler,
                             .user_ctx = nullptr};
    httpd_uri_t status_uri = {.uri = "/ota/status",
                              .method = HTTP_GET,
                              .handler = StatusHandler,
                              .user_ctx = nullptr};
    httpd_uri_t chunk_uri = {.uri = "/ota/chunk",
                             .method = HTTP_POST,
                             .handler = ChunkHandler,
                             .user_ctx = nullptr};
    httpd_register_uri_handler(s_server, &index_uri);
    httpd_register_uri_handler(s_server, &begin_uri);
    httpd_register_uri_handler(s_server, &status_uri);
    httpd_register_uri_handler(s_server, &chunk_uri);
    httpd_uri_t assets_begin_uri = {.uri = "/assets/begin",
                                    .method = HTTP_POST,
                                    .handler = AssetsBeginHandler,
                                    .user_ctx = nullptr};
    httpd_uri_t assets_chunk_uri = {.uri = "/assets/chunk",
                                    .method = HTTP_POST,
                                    .handler = AssetsChunkHandler,
                                    .user_ctx = nullptr};
    httpd_register_uri_handler(s_server, &assets_begin_uri);
    httpd_register_uri_handler(s_server, &assets_chunk_uri);

    if (s_timer == nullptr) {
        esp_timer_create_args_t args = {.callback = IdleTimeout,
                                        .arg = nullptr,
                                        .dispatch_method = ESP_TIMER_TASK,
                                        .name = "local_ota_idle",
                                        .skip_unhandled_events = false};
        esp_timer_create(&args, &s_timer);
    }
    esp_timer_start_once(s_timer, OTA_IDLE_TIMEOUT_US);

    std::string url = "http://" + ip + "/";
    ShowOverlay(url);
    ESP_LOGI(TAG, "Local OTA started at %s", url.c_str());
}
