/**
 * μAPub - Micro ActivityPub Server
 *
 * Core ActivityPub protocol implementation for microcontrollers
 */

#ifndef UAPUB_H
#define UAPUB_H

#include <stdint.h>
#include <stdbool.h>
#include <time.h>

/* Activity Types */
typedef enum {
    ACTIVITY_TYPE_NOTE,
    ACTIVITY_TYPE_FOLLOW,
    ACTIVITY_TYPE_ACCEPT,
    ACTIVITY_TYPE_LIKE,
    ACTIVITY_TYPE_ANNOUNCE,
    ACTIVITY_TYPE_UNKNOWN
} activity_type_t;

/* Activity Structure (in-memory representation) */
typedef struct {
    char id[128];                    /* Activity ID (URL) */
    activity_type_t type;            /* Activity type */
    char actor[256];                 /* Actor URL */
    char content[MAX_CONTENT_LENGTH]; /* Note content (if applicable) */
    time_t published;                /* Publication timestamp */
    bool is_public;                  /* Public vs followers-only */
} activity_t;

/* Follower Structure */
typedef struct {
    char actor_url[256];             /* Follower's actor URL */
    char inbox_url[256];             /* Follower's inbox for delivery */
    time_t followed_at;              /* When they followed */
} follower_t;

/* Server State */
typedef struct {
    activity_t activities[MAX_ACTIVITIES];  /* Ring buffer of activities */
    uint32_t activity_count;                /* Total activities created */
    uint32_t activity_head;                 /* Ring buffer head index */

    follower_t followers[MAX_FOLLOWERS];    /* Follower list */
    uint32_t follower_count;                /* Number of followers */

    char public_key_pem[512];               /* RSA public key (PEM format) */
    char private_key_pem[1024];             /* RSA private key (PEM format) */
} uapub_state_t;

/* Core Functions */

/**
 * Initialize μAPub server
 */
void uapub_init(void);

/**
 * Get server state
 */
uapub_state_t* uapub_get_state(void);

/**
 * Generate WebFinger response
 * Returns JSON string (must be freed by caller)
 */
char* uapub_webfinger_response(const char* resource);

/**
 * Generate Actor profile JSON-LD
 * Returns JSON string (must be freed by caller)
 */
char* uapub_actor_response(void);

/**
 * Generate Outbox collection
 * Returns JSON string (must be freed by caller)
 */
char* uapub_outbox_response(void);

/**
 * Generate Followers collection
 * Returns JSON string (must be freed by caller)
 */
char* uapub_followers_response(void);

/**
 * Create a new Note activity (post)
 * Returns activity ID (URL) or NULL on error
 */
const char* uapub_create_note(const char* content, bool is_public);

/**
 * Process incoming activity (Inbox handler)
 * Returns true if processed successfully
 */
bool uapub_process_inbox_activity(const char* json_data);

/**
 * Add a follower
 * Returns true if added successfully
 */
bool uapub_add_follower(const char* actor_url, const char* inbox_url);

/**
 * Remove a follower
 * Returns true if removed successfully
 */
bool uapub_remove_follower(const char* actor_url);

/**
 * Check if an actor is a follower
 */
bool uapub_is_follower(const char* actor_url);

/**
 * Get activity by index (0 = most recent)
 */
const activity_t* uapub_get_activity(uint32_t index);

/**
 * Generate ISO8601 timestamp
 */
void uapub_get_timestamp(char* buffer, size_t size);

/**
 * Send activity to follower's inbox (federated delivery)
 */
bool uapub_send_to_inbox(const char* inbox_url, const char* activity_json);

#endif /* UAPUB_H */
