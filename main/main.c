/**
 * μAPub - Main Application
 *
 * ESP32 HTTP Server with ActivityPub endpoints
 */

#include <string.h>
#include <sys/param.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_netif.h"
#include "esp_http_server.h"
#include "cJSON.h"

#include "config.h"
#include "uapub.h"

static const char *TAG = "main";

/* WiFi event group */
static EventGroupHandle_t s_wifi_event_group;
#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT      BIT1

static int s_retry_num = 0;
#define MAX_RETRY 5

/* HTTP Server handle */
static httpd_handle_t server = NULL;

/**
 * WiFi event handler
 */
static void event_handler(void* arg, esp_event_base_t event_base,
                         int32_t event_id, void* event_data) {
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        if (s_retry_num < MAX_RETRY) {
            esp_wifi_connect();
            s_retry_num++;
            ESP_LOGI(TAG, "Retry connecting to WiFi...");
        } else {
            xEventGroupSetBits(s_wifi_event_group, WIFI_FAIL_BIT);
        }
        ESP_LOGI(TAG, "Failed to connect to WiFi");
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI(TAG, "Got IP: " IPSTR, IP2STR(&event->ip_info.ip));
        s_retry_num = 0;
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
    }
}

/**
 * Initialize WiFi
 */
static void wifi_init_sta(void) {
    s_wifi_event_group = xEventGroupCreate();

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    esp_event_handler_instance_t instance_any_id;
    esp_event_handler_instance_t instance_got_ip;
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT,
                                                        ESP_EVENT_ANY_ID,
                                                        &event_handler,
                                                        NULL,
                                                        &instance_any_id));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT,
                                                        IP_EVENT_STA_GOT_IP,
                                                        &event_handler,
                                                        NULL,
                                                        &instance_got_ip));

    wifi_config_t wifi_config = {
        .sta = {
            .ssid = WIFI_SSID,
            .password = WIFI_PASSWORD,
            .threshold.authmode = WIFI_AUTH_WPA2_PSK,
        },
    };

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "WiFi initialization finished.");

    /* Wait for connection */
    EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group,
            WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
            pdFALSE,
            pdFALSE,
            portMAX_DELAY);

    if (bits & WIFI_CONNECTED_BIT) {
        ESP_LOGI(TAG, "Connected to WiFi SSID: %s", WIFI_SSID);
    } else if (bits & WIFI_FAIL_BIT) {
        ESP_LOGE(TAG, "Failed to connect to SSID: %s", WIFI_SSID);
    } else {
        ESP_LOGE(TAG, "Unexpected WiFi event");
    }
}

/**
 * WebFinger endpoint handler
 * GET /.well-known/webfinger?resource=acct:user@domain
 */
static esp_err_t webfinger_handler(httpd_req_t *req) {
    ESP_LOGI(TAG, "WebFinger request");

    /* Parse query parameter */
    char query[256];
    if (httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK) {
        char resource[256] = {0};
        if (httpd_query_key_value(query, "resource", resource, sizeof(resource)) == ESP_OK) {
            ESP_LOGI(TAG, "Resource: %s", resource);

            char* response = uapub_webfinger_response(resource);
            if (response) {
                httpd_resp_set_type(req, "application/jrd+json");
                httpd_resp_sendstr(req, response);
                free(response);
                return ESP_OK;
            }
        }
    }

    /* Not found */
    httpd_resp_send_404(req);
    return ESP_OK;
}

/**
 * Actor profile endpoint handler
 * GET /actor
 */
static esp_err_t actor_handler(httpd_req_t *req) {
    ESP_LOGI(TAG, "Actor request");

    char* response = uapub_actor_response();
    if (response) {
        httpd_resp_set_type(req, "application/activity+json");
        httpd_resp_sendstr(req, response);
        free(response);
        return ESP_OK;
    }

    httpd_resp_send_500(req);
    return ESP_OK;
}

/**
 * Outbox endpoint handler
 * GET /actor/outbox - Get recent activities
 * POST /actor/outbox - Create new activity
 */
static esp_err_t outbox_handler(httpd_req_t *req) {
    if (req->method == HTTP_GET) {
        ESP_LOGI(TAG, "Outbox GET request");

        char* response = uapub_outbox_response();
        if (response) {
            httpd_resp_set_type(req, "application/activity+json");
            httpd_resp_sendstr(req, response);
            free(response);
            return ESP_OK;
        }
    } else if (req->method == HTTP_POST) {
        ESP_LOGI(TAG, "Outbox POST request");

        /* Read request body */
        char content[MAX_ACTIVITY_SIZE];
        int ret = httpd_req_recv(req, content, MIN(req->content_len, sizeof(content) - 1));
        if (ret <= 0) {
            if (ret == HTTPD_SOCK_ERR_TIMEOUT) {
                httpd_resp_send_408(req);
            }
            return ESP_FAIL;
        }
        content[ret] = '\0';

        ESP_LOGI(TAG, "Received: %s", content);

        /* Parse JSON */
        cJSON *root = cJSON_Parse(content);
        if (!root) {
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid JSON");
            return ESP_OK;
        }

        cJSON *type_obj = cJSON_GetObjectItem(root, "type");
        cJSON *content_obj = cJSON_GetObjectItem(root, "content");

        if (type_obj && content_obj &&
            strcmp(type_obj->valuestring, "Note") == 0 &&
            cJSON_IsString(content_obj)) {

            /* Create note */
            const char* activity_id = uapub_create_note(content_obj->valuestring, true);

            if (activity_id) {
                /* Return created activity */
                cJSON *response_obj = cJSON_CreateObject();
                cJSON_AddStringToObject(response_obj, "id", activity_id);
                cJSON_AddStringToObject(response_obj, "type", "Create");

                char* response_str = cJSON_PrintUnformatted(response_obj);
                httpd_resp_set_type(req, "application/activity+json");
                httpd_resp_set_status(req, "201 Created");
                httpd_resp_sendstr(req, response_str);

                free(response_str);
                cJSON_Delete(response_obj);
                cJSON_Delete(root);
                return ESP_OK;
            }
        }

        cJSON_Delete(root);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid activity");
        return ESP_OK;
    }

    httpd_resp_send_500(req);
    return ESP_OK;
}

/**
 * Inbox endpoint handler
 * POST /actor/inbox - Receive federated activities
 */
static esp_err_t inbox_handler(httpd_req_t *req) {
    ESP_LOGI(TAG, "Inbox POST request");

    /* Read request body */
    char content[MAX_ACTIVITY_SIZE];
    int ret = httpd_req_recv(req, content, MIN(req->content_len, sizeof(content) - 1));
    if (ret <= 0) {
        if (ret == HTTPD_SOCK_ERR_TIMEOUT) {
            httpd_resp_send_408(req);
        }
        return ESP_FAIL;
    }
    content[ret] = '\0';

    ESP_LOGI(TAG, "Inbox received: %s", content);

    /* Process activity */
    if (uapub_process_inbox_activity(content)) {
        httpd_resp_set_status(req, "202 Accepted");
        httpd_resp_sendstr(req, "");
        return ESP_OK;
    }

    httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Failed to process activity");
    return ESP_OK;
}

/**
 * Followers endpoint handler
 * GET /actor/followers
 */
static esp_err_t followers_handler(httpd_req_t *req) {
    ESP_LOGI(TAG, "Followers request");

    char* response = uapub_followers_response();
    if (response) {
        httpd_resp_set_type(req, "application/activity+json");
        httpd_resp_sendstr(req, response);
        free(response);
        return ESP_OK;
    }

    httpd_resp_send_500(req);
    return ESP_OK;
}

/**
 * Root endpoint - Simple info page
 */
static esp_err_t root_handler(httpd_req_t *req) {
    const char* html =
        "<!DOCTYPE html><html><head><title>μAPub</title></head><body>"
        "<h1>μAPub - Micro ActivityPub Server</h1>"
        "<p>Running on ESP32!</p>"
        "<h2>Instance Info</h2>"
        "<ul>"
        "<li><strong>Domain:</strong> " DOMAIN "</li>"
        "<li><strong>Username:</strong> " USERNAME "</li>"
        "<li><strong>Display Name:</strong> " DISPLAY_NAME "</li>"
        "</ul>"
        "<h2>Endpoints</h2>"
        "<ul>"
        "<li><a href=\"/.well-known/webfinger?resource=acct:" USERNAME "@" DOMAIN "\">WebFinger</a></li>"
        "<li><a href=\"/actor\">Actor Profile</a></li>"
        "<li><a href=\"/actor/outbox\">Outbox</a></li>"
        "<li><a href=\"/actor/followers\">Followers</a></li>"
        "</ul>"
        "<h2>Follow from Mastodon</h2>"
        "<p>Search for: <code>@" USERNAME "@" DOMAIN "</code></p>"
        "</body></html>";

    httpd_resp_set_type(req, "text/html");
    httpd_resp_sendstr(req, html);
    return ESP_OK;
}

/**
 * Start HTTP server
 */
static httpd_handle_t start_webserver(void) {
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = HTTP_SERVER_PORT;
    config.max_uri_handlers = 8;
    config.uri_match_fn = httpd_uri_match_wildcard;

    ESP_LOGI(TAG, "Starting HTTP Server on port %d", config.server_port);

    if (httpd_start(&server, &config) == ESP_OK) {
        /* Register URI handlers */
        httpd_uri_t root_uri = {
            .uri       = "/",
            .method    = HTTP_GET,
            .handler   = root_handler,
            .user_ctx  = NULL
        };
        httpd_register_uri_handler(server, &root_uri);

        httpd_uri_t webfinger_uri = {
            .uri       = "/.well-known/webfinger",
            .method    = HTTP_GET,
            .handler   = webfinger_handler,
            .user_ctx  = NULL
        };
        httpd_register_uri_handler(server, &webfinger_uri);

        httpd_uri_t actor_uri = {
            .uri       = "/actor",
            .method    = HTTP_GET,
            .handler   = actor_handler,
            .user_ctx  = NULL
        };
        httpd_register_uri_handler(server, &actor_uri);

        httpd_uri_t outbox_get_uri = {
            .uri       = "/actor/outbox",
            .method    = HTTP_GET,
            .handler   = outbox_handler,
            .user_ctx  = NULL
        };
        httpd_register_uri_handler(server, &outbox_get_uri);

        httpd_uri_t outbox_post_uri = {
            .uri       = "/actor/outbox",
            .method    = HTTP_POST,
            .handler   = outbox_handler,
            .user_ctx  = NULL
        };
        httpd_register_uri_handler(server, &outbox_post_uri);

        httpd_uri_t inbox_uri = {
            .uri       = "/actor/inbox",
            .method    = HTTP_POST,
            .handler   = inbox_handler,
            .user_ctx  = NULL
        };
        httpd_register_uri_handler(server, &inbox_uri);

        httpd_uri_t followers_uri = {
            .uri       = "/actor/followers",
            .method    = HTTP_GET,
            .handler   = followers_handler,
            .user_ctx  = NULL
        };
        httpd_register_uri_handler(server, &followers_uri);

        ESP_LOGI(TAG, "HTTP Server started successfully");
        return server;
    }

    ESP_LOGE(TAG, "Failed to start HTTP Server");
    return NULL;
}

/**
 * Main application entry point
 */
void app_main(void) {
    ESP_LOGI(TAG, "μAPub - Micro ActivityPub Server for ESP32");
    ESP_LOGI(TAG, "======================================");

    /* Initialize NVS */
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    /* Initialize μAPub */
    uapub_init();

    /* Connect to WiFi */
    wifi_init_sta();

    /* Start HTTP server */
    start_webserver();

    /* Print instance info */
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "μAPub is now running!");
    ESP_LOGI(TAG, "Domain: %s", DOMAIN);
    ESP_LOGI(TAG, "Username: %s", USERNAME);
    ESP_LOGI(TAG, "ActivityPub Handle: @%s@%s", USERNAME, DOMAIN);
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "To follow from Mastodon, search for: @%s@%s", USERNAME, DOMAIN);
    ESP_LOGI(TAG, "");

    /* Create a demo post */
    uapub_create_note("Hello Fediverse! I'm a bot running on ESP32 microcontroller!", true);

    /* Main loop */
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
