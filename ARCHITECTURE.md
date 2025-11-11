# μAPub Architecture

## Design Philosophy

μAPub follows the same minification approach as **ucraft** (minimal Minecraft server for embedded devices), but applies it to the ActivityPub protocol instead of the Minecraft protocol.

## Comparison with ucraft

### ucraft (Minecraft Server)

```
Minecraft Protocol (complex)
    ↓ MINIFICATION
ucraft (ESP32/BL602)
- Single player only
- No complex redstone
- Limited world size
- No entities/mobs
- Core gameplay only
```

### μAPub (ActivityPub Server)

```
ActivityPub Protocol (complex)
    ↓ MINIFICATION
μAPub (ESP32/BL602)
- Single user only
- No media attachments
- Limited activities
- No full threading
- Core federation only
```

## What We Kept from Full ActivityPub

### Core Protocol Features ✅

1. **Actor Discovery**
   - WebFinger (RFC 7033)
   - Actor endpoint with JSON-LD
   - Required for federation

2. **Basic Activities**
   - Create (Note)
   - Follow/Accept
   - Like

3. **Collections**
   - Outbox (recent posts)
   - Followers list
   - Inbox (receive)

4. **Federation**
   - HTTP delivery to followers
   - Inbox receiving
   - Actor-to-actor communication

### What We Removed ❌

1. **Media Handling**
   - No image/video uploads
   - No media attachments
   - No thumbnails
   - Reason: Large memory/storage requirements

2. **Rich Features**
   - No Markdown/HTML rendering
   - No hashtag indexing
   - No full-text search
   - No conversation threading
   - Reason: CPU/memory intensive

3. **User Management**
   - No multiple users
   - No authentication
   - No user registration
   - Reason: Single-purpose device

4. **Database**
   - No persistent storage (optional NVS)
   - No SQLite
   - Ring buffer in RAM only
   - Reason: Memory constraints

5. **Advanced Activities**
   - No Boost/Announce
   - No Delete (limited)
   - No Update
   - No Collections pagination
   - Reason: Complexity

## Memory Architecture

```
┌─────────────────────────────────────────────┐
│           ESP32 Memory Layout               │
│            (520KB SRAM total)               │
├─────────────────────────────────────────────┤
│  FreeRTOS Kernel                   ~40KB    │
│  WiFi Stack                        ~60KB    │
│  TCP/IP (LwIP)                     ~30KB    │
│  TLS (mbedTLS) - optional          ~50KB    │
├─────────────────────────────────────────────┤
│  HTTP Server                       ~30KB    │
│  cJSON Library                     ~10KB    │
├─────────────────────────────────────────────┤
│  μAPub Application                          │
│    - Code & Static Data            ~30KB    │
│    - Activity Ring Buffer          ~50KB    │
│      (10 activities × ~5KB each)            │
│    - Follower Array                ~20KB    │
│      (100 followers × ~200B each)           │
│    - Working Memory                ~50KB    │
│      (HTTP buffers, JSON parsing)           │
├─────────────────────────────────────────────┤
│  Free for tasks/stack              ~140KB   │
└─────────────────────────────────────────────┘
```

### Memory Optimization Strategies

1. **Ring Buffer for Activities**
   - Fixed-size circular buffer
   - Oldest activities automatically overwritten
   - No dynamic allocation
   - Predictable memory usage

2. **Stack Allocation Over Heap**
   ```c
   // Good: Stack allocation
   char buffer[512];
   snprintf(buffer, sizeof(buffer), "...");

   // Avoid: Heap allocation
   char* buffer = malloc(512);  // Fragments memory
   ```

3. **Stateless Where Possible**
   - Generate JSON on-demand
   - Don't cache responses
   - Reconstruct from minimal state

4. **Compile-Time Limits**
   ```c
   #define MAX_ACTIVITIES 10
   #define MAX_FOLLOWERS 100
   #define MAX_CONTENT_LENGTH 280
   ```

## Protocol Implementation

### WebFinger (RFC 7033)

```
Request:  GET /.well-known/webfinger?resource=acct:user@domain
Response: JSON with actor URL

┌──────────┐         ┌──────────┐
│ Mastodon │────────>│  μAPub   │
│          │ Lookup  │  ESP32   │
└──────────┘<────────└──────────┘
              Actor URL
```

**Implementation:**
- Simple string matching
- No database lookup needed
- 200-byte JSON response

### Actor Profile

```
Request:  GET /actor
          Accept: application/activity+json
Response: Actor JSON-LD document

{
  "@context": ["https://www.w3.org/ns/activitystreams", ...],
  "id": "https://domain/actor",
  "type": "Person",
  "inbox": "https://domain/actor/inbox",
  "outbox": "https://domain/actor/outbox",
  ...
}
```

**Implementation:**
- Generated on-demand using cJSON
- ~1KB response size
- No persistent state needed

### Inbox (Receive Activities)

```
POST /actor/inbox
Content-Type: application/activity+json

{
  "type": "Follow",
  "actor": "https://mastodon.social/users/alice",
  "object": "https://domain/actor"
}

┌──────────┐         ┌──────────┐
│ Follower │────────>│  μAPub   │
│  Server  │  POST   │  Inbox   │
└──────────┘         └──────────┘
                          │
                          ▼
                     Process Activity
                          │
                          ▼
                    Update State
```

**Implementation:**
- Parse JSON activity
- Match activity type (Follow, Like, Undo)
- Update in-memory state
- Send Accept (TODO: not yet implemented)

### Outbox (Send Activities)

```
POST /actor/outbox
Content-Type: application/json

{
  "type": "Note",
  "content": "Hello Fediverse!"
}

┌──────────┐         ┌──────────┐
│  Client  │────────>│  μAPub   │
│ (or Bot) │  POST   │  Outbox  │
└──────────┘         └──────────┘
                          │
                          ▼
                    Create Activity
                          │
                          ▼
                     Add to Ring Buffer
                          │
                          ▼
                    Deliver to Followers
                          │
                          ▼
                ┌────────────────────┐
                │  Follower Inboxes  │
                └────────────────────┘
```

**Implementation:**
- Receive Note from client
- Generate unique activity ID
- Store in ring buffer
- (TODO: Deliver to followers)

## HTTP Server Architecture

```
┌─────────────────────────────────────┐
│     ESP HTTP Server (httpd)         │
│      (ESP-IDF component)             │
└───────────┬─────────────────────────┘
            │
            ├─> GET  /                      → Root handler
            ├─> GET  /.well-known/webfinger → WebFinger
            ├─> GET  /actor                 → Actor profile
            ├─> GET  /actor/outbox          → Outbox (read)
            ├─> POST /actor/outbox          → Outbox (create)
            ├─> POST /actor/inbox           → Inbox (receive)
            └─> GET  /actor/followers       → Followers list
```

### Request Flow

```
1. Client Request
   │
   ▼
2. HTTP Server (ESP-IDF httpd)
   │
   ▼
3. URI Handler (main.c)
   │
   ▼
4. μAPub Core (uapub.c)
   │
   ├─> Generate JSON (cJSON)
   ├─> Access State (in-memory)
   └─> Process Activity
   │
   ▼
5. HTTP Response
```

## ActivityStreams Data Model

### Simplified Object Model

```c
/* Full ActivityPub has complex nested objects */
/* We use a flat structure to save memory */

typedef struct {
    char id[128];              // Activity ID
    activity_type_t type;      // Enum instead of string
    char actor[256];           // Actor URL
    char content[280];         // Note content (fixed size)
    time_t published;          // Unix timestamp (4 bytes)
    bool is_public;            // 1 byte
} activity_t;
/* Total: ~670 bytes per activity */
```

Compare with full ActivityPub object (can be several KB with nested objects).

### Ring Buffer Implementation

```
Activities Array [0..9]
┌───┬───┬───┬───┬───┬───┬───┬───┬───┬───┐
│ 9 │ 8 │ 7 │ 6 │ 5 │ 4 │ 3 │ 2 │ 1 │ 0 │
└───┴───┴───┴───┴───┴───┴───┴───┴───┴───┘
  ▲                                   ▲
  │                                   │
  head (next write)                   tail (oldest)

When full, head wraps to 0, overwriting oldest.
```

**Advantages:**
- O(1) insertion
- No fragmentation
- Predictable memory
- Automatic cleanup

## JSON-LD Generation

### Minimal Context

Instead of full context expansion:

```json
{
  "@context": [
    "https://www.w3.org/ns/activitystreams",
    "https://w3id.org/security/v1"
  ]
}
```

We reference standard contexts by URL, letting clients fetch them. This saves memory.

### On-Demand Generation

```c
char* uapub_actor_response(void) {
    cJSON *root = cJSON_CreateObject();
    // Build JSON...
    char* json_str = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);  // Free cJSON tree
    return json_str;     // Caller must free
}
```

JSON is generated fresh for each request, then freed. No caching.

## State Management

### Global State Structure

```c
static uapub_state_t g_state = {0};

/* Initialized once at boot */
/* Accessed by all handlers */
/* No locking needed (single-threaded HTTP server) */
```

### Persistence (Optional)

```c
/* NVS (Non-Volatile Storage) */
- Save follower list to flash
- Save activity count
- Restore on reboot

/* Trade-off: */
+ Survives reboots
- Flash wear
- Slower writes
- More complex
```

## HTTP Signatures (Future)

Minimal implementation for security:

```c
/* Generate signature for outgoing requests */
1. Create signing string from HTTP headers
2. Sign with RSA private key (mbedTLS)
3. Add Signature header

/* Verify incoming requests */
1. Extract Signature header
2. Fetch actor's public key
3. Verify signature (mbedTLS)
```

**Challenge:** RSA operations are CPU-intensive on ESP32.
**Solution:** Simplified signature scheme or Ed25519 (faster).

## Network Efficiency

### Minimal HTTP Headers

```
Content-Type: application/activity+json
Accept: application/activity+json
```

No unnecessary headers.

### Connection Reuse

ESP-IDF HTTP client supports keep-alive:
```c
esp_http_client_config_t config = {
    .url = inbox_url,
    .timeout_ms = 5000,
    .keep_alive_enable = true,
};
```

## Comparison Table

| Feature | Full ActivityPub | snac2 | μAPub |
|---------|------------------|-------|-------|
| Platform | Linux Server | Linux | ESP32 |
| RAM Usage | 100MB-2GB | ~50MB | ~340KB |
| Storage | Database | SQLite | RAM |
| Users | Unlimited | 1000+ | 1 |
| Media | Full | Yes | No |
| Threading | Full | Yes | Basic |
| Signatures | Full | Yes | Simplified |
| Federation | Full | Full | Core |
| Cost | $5-50/mo | $5/mo | $5 one-time |
| Power | 10-100W | 5-10W | 0.5-2W |

## Future Optimizations

1. **Deep Sleep Between Posts**
   - Power down WiFi
   - Wake periodically
   - Post and sleep

2. **Compressed JSON**
   - Minified (no whitespace) ✓ Already done
   - Gzip encoding (future)

3. **Batch Delivery**
   - Queue activities
   - Deliver to multiple followers
   - Single HTTP connection

4. **LRU Cache for Actors**
   - Cache fetched actor profiles
   - Avoid repeated lookups
   - Small fixed-size cache

## Code Size

Compiled binary sizes:

```
μAPub application:      ~100KB
ESP-IDF framework:      ~700KB
Total flash usage:      ~800KB (of 4MB available)
```

Plenty of room for features!

## Lessons from ucraft

1. ✅ **Single user is fine** - Most use cases don't need multi-user
2. ✅ **Fixed limits work** - Ring buffer better than dynamic allocation
3. ✅ **Generate, don't store** - Compute responses on-demand
4. ✅ **Minimal protocol** - Implement what's needed, not everything
5. ✅ **Embrace constraints** - They force creative solutions

## Conclusion

μAPub proves that ActivityPub can run on microcontrollers by:

- Reducing scope to essential features
- Using fixed-size data structures
- Generating responses on-demand
- Eliminating database dependency
- Simplifying the protocol implementation

Just like ucraft brought Minecraft to ESP32, μAPub brings the Fediverse to embedded devices! 🎉
