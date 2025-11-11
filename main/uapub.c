/**
 * μAPub - Micro ActivityPub Server Implementation
 */

#include <string.h>
#include <stdio.h>
#include <time.h>
#include <sys/time.h>
#include "esp_log.h"
#include "esp_http_client.h"
#include "cJSON.h"
#include "uapub.h"
#include "config.h"

static const char *TAG = "uapub";

/* Global server state */
static uapub_state_t g_state = {0};

/* Forward declarations */
static void generate_activity_id(char* buffer, size_t size, uint32_t activity_num);

/**
 * Initialize μAPub server
 */
void uapub_init(void) {
    ESP_LOGI(TAG, "Initializing μAPub server");
    ESP_LOGI(TAG, "Domain: %s", DOMAIN);
    ESP_LOGI(TAG, "Username: %s", USERNAME);

    memset(&g_state, 0, sizeof(uapub_state_t));

    /* TODO: Generate RSA keypair for HTTP signatures */
    /* For now, we'll operate without signatures (not recommended for production) */
    strcpy(g_state.public_key_pem, "");
    strcpy(g_state.private_key_pem, "");

    ESP_LOGI(TAG, "μAPub initialized successfully");
}

/**
 * Get server state
 */
uapub_state_t* uapub_get_state(void) {
    return &g_state;
}

/**
 * Generate ISO8601 timestamp
 */
void uapub_get_timestamp(char* buffer, size_t size) {
    time_t now;
    struct tm timeinfo;

    time(&now);
    gmtime_r(&now, &timeinfo);

    strftime(buffer, size, "%Y-%m-%dT%H:%M:%SZ", &timeinfo);
}

/**
 * Generate activity ID URL
 */
static void generate_activity_id(char* buffer, size_t size, uint32_t activity_num) {
    snprintf(buffer, size, "https://%s/activities/%u", DOMAIN, activity_num);
}

/**
 * Generate WebFinger response
 */
char* uapub_webfinger_response(const char* resource) {
    ESP_LOGI(TAG, "Generating WebFinger response for: %s", resource);

    /* Expected format: acct:USERNAME@DOMAIN */
    char expected[256];
    snprintf(expected, sizeof(expected), "acct:%s@%s", USERNAME, DOMAIN);

    if (strcmp(resource, expected) != 0) {
        ESP_LOGW(TAG, "Resource mismatch: expected %s, got %s", expected, resource);
        return NULL;
    }

    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "subject", expected);

    cJSON *links = cJSON_CreateArray();
    cJSON *link = cJSON_CreateObject();
    cJSON_AddStringToObject(link, "rel", "self");
    cJSON_AddStringToObject(link, "type", "application/activity+json");
    cJSON_AddStringToObject(link, "href", ACTOR_URL);
    cJSON_AddItemToArray(links, link);
    cJSON_AddItemToObject(root, "links", links);

    char* json_str = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);

    return json_str;
}

/**
 * Generate Actor profile JSON-LD
 */
char* uapub_actor_response(void) {
    ESP_LOGI(TAG, "Generating Actor response");

    cJSON *root = cJSON_CreateObject();

    /* @context */
    cJSON *context = cJSON_CreateArray();
    cJSON_AddItemToArray(context, cJSON_CreateString(ACTIVITY_STREAMS_CONTEXT));
    cJSON_AddItemToArray(context, cJSON_CreateString(SECURITY_CONTEXT));
    cJSON_AddItemToObject(root, "@context", context);

    /* Basic actor properties */
    cJSON_AddStringToObject(root, "id", ACTOR_URL);
    cJSON_AddStringToObject(root, "type", "Person");
    cJSON_AddStringToObject(root, "preferredUsername", USERNAME);
    cJSON_AddStringToObject(root, "name", DISPLAY_NAME);
    cJSON_AddStringToObject(root, "summary", BIO);
    cJSON_AddStringToObject(root, "inbox", INBOX_URL);
    cJSON_AddStringToObject(root, "outbox", OUTBOX_URL);
    cJSON_AddStringToObject(root, "followers", FOLLOWERS_URL);

    /* Public key (simplified - empty for now) */
    if (strlen(g_state.public_key_pem) > 0) {
        cJSON *publicKey = cJSON_CreateObject();
        cJSON_AddStringToObject(publicKey, "id", ACTOR_URL "#main-key");
        cJSON_AddStringToObject(publicKey, "owner", ACTOR_URL);
        cJSON_AddStringToObject(publicKey, "publicKeyPem", g_state.public_key_pem);
        cJSON_AddItemToObject(root, "publicKey", publicKey);
    }

    char* json_str = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);

    return json_str;
}

/**
 * Generate Outbox collection
 */
char* uapub_outbox_response(void) {
    ESP_LOGI(TAG, "Generating Outbox response");

    cJSON *root = cJSON_CreateObject();

    cJSON_AddStringToObject(root, "@context", ACTIVITY_STREAMS_CONTEXT);
    cJSON_AddStringToObject(root, "id", OUTBOX_URL);
    cJSON_AddStringToObject(root, "type", "OrderedCollection");
    cJSON_AddNumberToObject(root, "totalItems",
        g_state.activity_count > MAX_ACTIVITIES ? MAX_ACTIVITIES : g_state.activity_count);

    /* Add recent activities */
    cJSON *items = cJSON_CreateArray();

    uint32_t count = g_state.activity_count > MAX_ACTIVITIES ? MAX_ACTIVITIES : g_state.activity_count;
    for (uint32_t i = 0; i < count; i++) {
        const activity_t *activity = uapub_get_activity(i);
        if (activity && activity->type == ACTIVITY_TYPE_NOTE) {
            cJSON *item = cJSON_CreateObject();
            cJSON_AddStringToObject(item, "id", activity->id);
            cJSON_AddStringToObject(item, "type", "Create");
            cJSON_AddStringToObject(item, "actor", ACTOR_URL);

            /* Embedded Note object */
            cJSON *object = cJSON_CreateObject();
            char note_id[256];
            snprintf(note_id, sizeof(note_id), "%s/note", activity->id);
            cJSON_AddStringToObject(object, "id", note_id);
            cJSON_AddStringToObject(object, "type", "Note");
            cJSON_AddStringToObject(object, "attributedTo", ACTOR_URL);
            cJSON_AddStringToObject(object, "content", activity->content);

            char timestamp[32];
            struct tm timeinfo;
            gmtime_r(&activity->published, &timeinfo);
            strftime(timestamp, sizeof(timestamp), "%Y-%m-%dT%H:%M:%SZ", &timeinfo);
            cJSON_AddStringToObject(object, "published", timestamp);

            /* Addressing */
            if (activity->is_public) {
                cJSON *to = cJSON_CreateArray();
                cJSON_AddItemToArray(to, cJSON_CreateString("https://www.w3.org/ns/activitystreams#Public"));
                cJSON_AddItemToObject(object, "to", to);
            }

            cJSON_AddItemToObject(item, "object", object);
            cJSON_AddItemToArray(items, item);
        }
    }

    cJSON_AddItemToObject(root, "orderedItems", items);

    char* json_str = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);

    return json_str;
}

/**
 * Generate Followers collection
 */
char* uapub_followers_response(void) {
    ESP_LOGI(TAG, "Generating Followers response");

    cJSON *root = cJSON_CreateObject();

    cJSON_AddStringToObject(root, "@context", ACTIVITY_STREAMS_CONTEXT);
    cJSON_AddStringToObject(root, "id", FOLLOWERS_URL);
    cJSON_AddStringToObject(root, "type", "Collection");
    cJSON_AddNumberToObject(root, "totalItems", g_state.follower_count);

    /* Add follower URLs */
    cJSON *items = cJSON_CreateArray();
    for (uint32_t i = 0; i < g_state.follower_count; i++) {
        cJSON_AddItemToArray(items, cJSON_CreateString(g_state.followers[i].actor_url));
    }
    cJSON_AddItemToObject(root, "items", items);

    char* json_str = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);

    return json_str;
}

/**
 * Create a new Note activity
 */
const char* uapub_create_note(const char* content, bool is_public) {
    if (!content || strlen(content) == 0 || strlen(content) > MAX_CONTENT_LENGTH) {
        ESP_LOGE(TAG, "Invalid content length");
        return NULL;
    }

    ESP_LOGI(TAG, "Creating Note: %s", content);

    /* Get slot in ring buffer */
    uint32_t index = g_state.activity_head;
    activity_t *activity = &g_state.activities[index];

    /* Fill in activity */
    generate_activity_id(activity->id, sizeof(activity->id), g_state.activity_count);
    activity->type = ACTIVITY_TYPE_NOTE;
    snprintf(activity->actor, sizeof(activity->actor), "%s", ACTOR_URL);
    strncpy(activity->content, content, sizeof(activity->content) - 1);
    activity->content[sizeof(activity->content) - 1] = '\0';
    time(&activity->published);
    activity->is_public = is_public;

    /* Advance ring buffer */
    g_state.activity_head = (g_state.activity_head + 1) % MAX_ACTIVITIES;
    g_state.activity_count++;

    ESP_LOGI(TAG, "Created activity: %s", activity->id);

    /* TODO: Deliver to followers' inboxes */

    return activity->id;
}

/**
 * Get activity by index (0 = most recent)
 */
const activity_t* uapub_get_activity(uint32_t index) {
    if (index >= MAX_ACTIVITIES || index >= g_state.activity_count) {
        return NULL;
    }

    /* Calculate actual index in ring buffer (reverse order) */
    uint32_t actual_index;
    if (g_state.activity_count <= MAX_ACTIVITIES) {
        /* Haven't wrapped yet */
        if (index >= g_state.activity_head) {
            return NULL;
        }
        actual_index = g_state.activity_head - 1 - index;
    } else {
        /* Ring buffer has wrapped */
        actual_index = (g_state.activity_head - 1 - index + MAX_ACTIVITIES) % MAX_ACTIVITIES;
    }

    return &g_state.activities[actual_index];
}

/**
 * Add a follower
 */
bool uapub_add_follower(const char* actor_url, const char* inbox_url) {
    if (g_state.follower_count >= MAX_FOLLOWERS) {
        ESP_LOGW(TAG, "Follower limit reached");
        return false;
    }

    /* Check if already following */
    if (uapub_is_follower(actor_url)) {
        ESP_LOGI(TAG, "Already following: %s", actor_url);
        return true;
    }

    follower_t *follower = &g_state.followers[g_state.follower_count];
    strncpy(follower->actor_url, actor_url, sizeof(follower->actor_url) - 1);
    strncpy(follower->inbox_url, inbox_url, sizeof(follower->inbox_url) - 1);
    time(&follower->followed_at);

    g_state.follower_count++;

    ESP_LOGI(TAG, "Added follower: %s (total: %u)", actor_url, g_state.follower_count);

    return true;
}

/**
 * Remove a follower
 */
bool uapub_remove_follower(const char* actor_url) {
    for (uint32_t i = 0; i < g_state.follower_count; i++) {
        if (strcmp(g_state.followers[i].actor_url, actor_url) == 0) {
            /* Shift remaining followers */
            for (uint32_t j = i; j < g_state.follower_count - 1; j++) {
                g_state.followers[j] = g_state.followers[j + 1];
            }
            g_state.follower_count--;
            ESP_LOGI(TAG, "Removed follower: %s", actor_url);
            return true;
        }
    }
    return false;
}

/**
 * Check if an actor is a follower
 */
bool uapub_is_follower(const char* actor_url) {
    for (uint32_t i = 0; i < g_state.follower_count; i++) {
        if (strcmp(g_state.followers[i].actor_url, actor_url) == 0) {
            return true;
        }
    }
    return false;
}

/**
 * Process incoming activity (Inbox handler)
 */
bool uapub_process_inbox_activity(const char* json_data) {
    ESP_LOGI(TAG, "Processing inbox activity");

    cJSON *root = cJSON_Parse(json_data);
    if (!root) {
        ESP_LOGE(TAG, "Failed to parse JSON");
        return false;
    }

    cJSON *type_obj = cJSON_GetObjectItem(root, "type");
    if (!type_obj || !cJSON_IsString(type_obj)) {
        ESP_LOGE(TAG, "No type field");
        cJSON_Delete(root);
        return false;
    }

    const char* type = type_obj->valuestring;
    ESP_LOGI(TAG, "Activity type: %s", type);

    bool success = false;

    if (strcmp(type, "Follow") == 0) {
        /* Handle Follow activity */
        cJSON *actor_obj = cJSON_GetObjectItem(root, "actor");
        cJSON *object_obj = cJSON_GetObjectItem(root, "object");

        if (actor_obj && object_obj && cJSON_IsString(actor_obj) && cJSON_IsString(object_obj)) {
            const char* actor = actor_obj->valuestring;
            const char* object = object_obj->valuestring;

            /* Verify they're trying to follow us */
            if (strcmp(object, ACTOR_URL) == 0) {
                ESP_LOGI(TAG, "Follow request from: %s", actor);

                /* TODO: Fetch actor profile to get inbox URL */
                /* For now, construct likely inbox URL */
                char inbox_url[256];
                snprintf(inbox_url, sizeof(inbox_url), "%s/inbox", actor);

                /* Add follower */
                if (uapub_add_follower(actor, inbox_url)) {
                    /* TODO: Send Accept activity back to follower */
                    ESP_LOGI(TAG, "TODO: Send Accept activity to %s", inbox_url);
                    success = true;
                }
            }
        }
    } else if (strcmp(type, "Like") == 0) {
        /* Handle Like activity */
        cJSON *actor_obj = cJSON_GetObjectItem(root, "actor");
        cJSON *object_obj = cJSON_GetObjectItem(root, "object");

        if (actor_obj && object_obj && cJSON_IsString(actor_obj)) {
            ESP_LOGI(TAG, "Like from: %s", actor_obj->valuestring);
            success = true;  /* Just log it for now */
        }
    } else if (strcmp(type, "Undo") == 0) {
        /* Handle Undo (e.g., unfollow) */
        cJSON *object_obj = cJSON_GetObjectItem(root, "object");
        if (object_obj && cJSON_IsObject(object_obj)) {
            cJSON *inner_type = cJSON_GetObjectItem(object_obj, "type");
            if (inner_type && strcmp(inner_type->valuestring, "Follow") == 0) {
                cJSON *actor_obj = cJSON_GetObjectItem(object_obj, "actor");
                if (actor_obj && cJSON_IsString(actor_obj)) {
                    uapub_remove_follower(actor_obj->valuestring);
                    success = true;
                }
            }
        }
    }

    cJSON_Delete(root);
    return success;
}

/**
 * Send activity to follower's inbox
 */
bool uapub_send_to_inbox(const char* inbox_url, const char* activity_json) {
    ESP_LOGI(TAG, "Sending activity to: %s", inbox_url);

    esp_http_client_config_t config = {
        .url = inbox_url,
        .method = HTTP_METHOD_POST,
        .timeout_ms = 5000,
    };

    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) {
        ESP_LOGE(TAG, "Failed to initialize HTTP client");
        return false;
    }

    esp_http_client_set_header(client, "Content-Type", "application/activity+json");
    esp_http_client_set_post_field(client, activity_json, strlen(activity_json));

    esp_err_t err = esp_http_client_perform(client);
    bool success = false;

    if (err == ESP_OK) {
        int status = esp_http_client_get_status_code(client);
        ESP_LOGI(TAG, "HTTP POST Status = %d", status);
        success = (status >= 200 && status < 300);
    } else {
        ESP_LOGE(TAG, "HTTP POST failed: %s", esp_err_to_name(err));
    }

    esp_http_client_cleanup(client);
    return success;
}
