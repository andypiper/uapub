/**
 * μAPub Configuration
 *
 * Configure your instance here or use menuconfig
 */

#ifndef UAPUB_CONFIG_H
#define UAPUB_CONFIG_H

/* Network Configuration */
#ifndef WIFI_SSID
#define WIFI_SSID "your-wifi-ssid"
#endif

#ifndef WIFI_PASSWORD
#define WIFI_PASSWORD "your-wifi-password"
#endif

/* Instance Configuration */
#ifndef DOMAIN
#define DOMAIN "example.com"  /* Your public domain pointing to this ESP32 */
#endif

#ifndef USERNAME
#define USERNAME "esp32bot"
#endif

#ifndef DISPLAY_NAME
#define DISPLAY_NAME "ESP32 ActivityPub Bot"
#endif

#ifndef BIO
#define BIO "A minimal ActivityPub server running on ESP32 microcontroller. Part of the Fediverse!"
#endif

/* Memory Constraints */
#define MAX_ACTIVITIES 10       /* Maximum activities to store in memory */
#define MAX_FOLLOWERS 100       /* Maximum followers to track */
#define MAX_ACTIVITY_SIZE 4096  /* Maximum size of a single activity (bytes) */
#define MAX_CONTENT_LENGTH 280  /* Maximum post content length (like Twitter) */

/* HTTP Server Configuration */
#define HTTP_SERVER_PORT 80

/* Protocol Settings */
#define ACTIVITY_STREAMS_CONTEXT "https://www.w3.org/ns/activitystreams"
#define SECURITY_CONTEXT "https://w3id.org/security/v1"

/* Feature Flags */
#define ENABLE_HTTP_SIGNATURES 0  /* Simplified - disabled by default for size */
#define ENABLE_NVS_PERSISTENCE 0  /* Save activities to flash */
#define ENABLE_DEBUG_LOGGING 1    /* Verbose logging */

/* URLs (constructed from DOMAIN) */
#define ACTOR_URL "https://" DOMAIN "/actor"
#define INBOX_URL "https://" DOMAIN "/actor/inbox"
#define OUTBOX_URL "https://" DOMAIN "/actor/outbox"
#define FOLLOWERS_URL "https://" DOMAIN "/actor/followers"

#endif /* UAPUB_CONFIG_H */
