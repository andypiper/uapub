# μAPub - Micro ActivityPub Server

A minimal ActivityPub server implementation designed to run on microcontrollers (ESP32, BL602, etc.), inspired by ucraft's approach to minification.

## Concept

Just as ucraft adapted a Minecraft server to run on constrained devices, μAPub (micro-ActivityPub) is a minimalist ActivityPub server that can run on microcontrollers with limited RAM and storage. This enables federated social networking from IoT devices!

## Design Philosophy

- **Minimal Memory Footprint**: Designed for devices with ~256KB RAM
- **Single User**: One actor per device (no multi-user support)
- **Core Protocol Only**: Implements essential ActivityPub/ActivityStreams features
- **No Database**: In-memory storage with optional persistence to flash
- **Stateless Where Possible**: Minimal state tracking
- **WiFi-First**: Built for connected microcontrollers

## Minimal ActivityPub Implementation

### What's Included (Core Features)

1. **WebFinger** (RFC 7033)
   - Resource discovery: `/.well-known/webfinger`
   - Enables federation and user lookup

2. **Actor Profile** (ActivityPub)
   - JSON-LD actor document at `/actor`
   - Basic profile: username, display name, bio
   - Public key for HTTP signatures (simplified)

3. **Outbox** (ActivityPub)
   - `/actor/outbox` - Read posts
   - Create simple Note objects
   - Limited to last N posts (configurable, default 10)

4. **Inbox** (ActivityPub)
   - `/actor/inbox` - Receive activities
   - Handle Follow/Accept-Follow
   - Handle Like activities
   - Basic activity filtering

5. **HTTP Signatures** (Simplified)
   - Basic signature generation for outgoing requests
   - Minimal verification for incoming (optional)

### What's NOT Included (For Size Constraints)

- ❌ Media attachments (images, video)
- ❌ Rich text/Markdown rendering
- ❌ Boost/Announce activities
- ❌ Multiple users
- ❌ Persistent followers database
- ❌ Full conversation threading
- ❌ Search functionality
- ❌ Admin interface
- ❌ Rate limiting (rely on reverse proxy)
- ❌ OAuth/Mastodon API

## Memory Budget

Target: ESP32 (520KB RAM, 4MB Flash)

```
Estimated Memory Usage:
- ESP-IDF + WiFi Stack:     ~100KB
- HTTP Server (async):       ~30KB
- JSON Parser (cJSON):       ~10KB
- TLS/mbedTLS (basic):       ~50KB
- Application Code:          ~30KB
- Activity Buffer:           ~50KB (10 posts × ~5KB each)
- Follower List:             ~20KB (100 followers × ~200B each)
- Working Memory:            ~50KB
--------------------------------
Total:                      ~340KB RAM
Flash Usage:                ~800KB
```

## Hardware Targets

- **ESP32** (primary target) - 520KB RAM, 4MB Flash, WiFi, BLE
- **ESP32-S3** - More RAM (512KB SRAM), better performance
- **ESP32-C3** - RISC-V, smaller but capable
- **BL602** - 276KB RAM, more constrained but possible

## Architecture

```
┌─────────────────────────────────────┐
│     WiFi Stack (ESP-IDF)            │
└─────────────┬───────────────────────┘
              │
┌─────────────▼───────────────────────┐
│   HTTP Server (ESP HTTP Server)     │
│   - WebFinger Handler                │
│   - Actor Handler                    │
│   - Inbox Handler                    │
│   - Outbox Handler                   │
└─────────────┬───────────────────────┘
              │
┌─────────────▼───────────────────────┐
│   ActivityPub Core (uapub.c)        │
│   - JSON-LD Generation               │
│   - Activity Processing              │
│   - HTTP Signatures                  │
└─────────────┬───────────────────────┘
              │
┌─────────────▼───────────────────────┐
│   Storage Layer                      │
│   - In-Memory Activity Ring Buffer   │
│   - Follower List (RAM)              │
│   - Optional NVS Persistence         │
└─────────────────────────────────────┘
```

## Protocol Coverage

### ActivityPub Specification Support

| Feature | Status | Notes |
|---------|--------|-------|
| Actor Discovery (WebFinger) | ✅ Full | Required for federation |
| Actor Document | ✅ Full | Basic profile info |
| Outbox (GET) | ✅ Limited | Last 10 activities only |
| Outbox (POST) | ✅ Limited | Create Note only |
| Inbox (POST) | ✅ Limited | Follow, Like only |
| HTTP Signatures | ⚠️ Basic | Sign outgoing, optional verify |
| ActivityStreams 2.0 | ✅ Core | Note, Follow, Accept, Like |
| Collections | ⚠️ Minimal | No pagination |
| Followers Collection | ⚠️ Minimal | List only, no pagination |
| Following Collection | ❌ None | Not implemented |
| Liked Collection | ❌ None | Not implemented |

## Quick Start

### Prerequisites

- ESP-IDF v5.0 or later
- ESP32 development board
- WiFi network

### Build and Flash

```bash
# Configure WiFi and domain
idf.py menuconfig

# Build
idf.py build

# Flash to ESP32
idf.py -p /dev/ttyUSB0 flash monitor
```

### Configuration

Edit `main/config.h` or use menuconfig:

```c
#define WIFI_SSID "your-network"
#define WIFI_PASSWORD "your-password"
#define DOMAIN "your-domain.com"  // Must be publicly accessible
#define USERNAME "bot"              // Your ActivityPub username
#define DISPLAY_NAME "ESP32 Bot"
#define BIO "I'm a bot running on an ESP32!"
```

### DNS Setup

Point your domain to your ESP32's public IP (or use reverse proxy):

```
your-domain.com A 203.0.113.42
```

### Testing Federation

Once running, you can follow your bot from Mastodon:

```
@bot@your-domain.com
```

## API Examples

### WebFinger Discovery

```bash
curl 'http://your-domain.com/.well-known/webfinger?resource=acct:bot@your-domain.com'
```

Response:
```json
{
  "subject": "acct:bot@your-domain.com",
  "links": [
    {
      "rel": "self",
      "type": "application/activity+json",
      "href": "http://your-domain.com/actor"
    }
  ]
}
```

### Actor Profile

```bash
curl -H 'Accept: application/activity+json' http://your-domain.com/actor
```

### Send a Post

```bash
curl -X POST http://your-domain.com/actor/outbox \
  -H 'Content-Type: application/json' \
  -d '{"type":"Note","content":"Hello from ESP32!"}'
```

## Development Roadmap

- [x] Core HTTP server
- [x] WebFinger implementation
- [x] Basic Actor profile
- [x] Inbox handler (Follow)
- [x] Outbox with Note creation
- [ ] HTTP Signatures (full)
- [ ] NVS persistence
- [ ] Follow accept workflow
- [ ] mDNS support
- [ ] Web UI (minimal HTML)
- [ ] OTA updates
- [ ] Deep sleep support

## Performance Metrics

Expected performance on ESP32 @ 240MHz:

- Memory usage: ~340KB RAM
- Handling ~10 requests/second
- WebFinger response: <50ms
- Activity processing: <100ms
- TLS handshake: ~500ms

## Comparison with Full Servers

| Feature | μAPub | snac2 | Mastodon | Pleroma |
|---------|-------|-------|----------|---------|
| RAM Usage | 340KB | ~50MB | ~2GB | ~500MB |
| Storage | 4MB | 100MB+ | 10GB+ | 1GB+ |
| Users | 1 | 1000+ | 10000+ | 10000+ |
| Media | No | Yes | Yes | Yes |
| Database | No | SQLite | PostgreSQL | PostgreSQL |
| Platform | MCU | Linux | Linux | Linux |

## Use Cases

- **IoT Social Bot**: Post sensor data to the Fediverse
- **Status Monitor**: Device health reporting
- **Home Automation**: Smart home notifications
- **Weather Station**: Automated weather updates
- **Educational**: Learn ActivityPub protocol
- **Art Projects**: Interactive installations

## License

MIT License - See LICENSE file

## Credits

Inspired by:
- **ucraft** - Minimal Minecraft server for embedded devices
- **snac2** - Simple, minimalist ActivityPub server
- **ActivityPub** - W3C Social Web Protocol

## Contributing

Contributions welcome! Key areas:

1. Memory optimization
2. Protocol coverage
3. Platform support (BL602, ESP8266)
4. Documentation
5. Example bots

## Links

- [ActivityPub Spec](https://www.w3.org/TR/activitypub/)
- [ActivityStreams 2.0](https://www.w3.org/TR/activitystreams-core/)
- [WebFinger RFC](https://tools.ietf.org/html/rfc7033)
- [HTTP Signatures](https://datatracker.ietf.org/doc/html/draft-cavage-http-signatures)

---

**Status**: 🚧 Work in Progress - Alpha Release

Built with ❤️ for the Fediverse and IoT
