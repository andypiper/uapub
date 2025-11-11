# μAPub Quick Start Guide

Get your micro ActivityPub server running in minutes!

## Prerequisites

### Hardware
- ESP32 development board (any variant with WiFi)
- USB cable for programming
- Stable internet connection

### Software
- [ESP-IDF v5.0+](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/get-started/) installed
- Git

## Step 1: Clone the Repository

```bash
git clone <repository-url>
cd uapub
```

## Step 2: Configure Your Instance

Edit `main/config.h` and set your configuration:

```c
/* Network Configuration */
#define WIFI_SSID "YourWiFiNetwork"
#define WIFI_PASSWORD "YourWiFiPassword"

/* Instance Configuration */
#define DOMAIN "your-domain.com"  // Must point to your ESP32's IP
#define USERNAME "mybot"
#define DISPLAY_NAME "My ESP32 Bot"
#define BIO "I'm a bot running on an ESP32!"
```

**Important:** Your `DOMAIN` must be publicly accessible and point to your ESP32's IP address!

## Step 3: Build the Project

```bash
# Set up ESP-IDF environment (do this in every new terminal)
. $HOME/esp/esp-idf/export.sh

# Build the project
idf.py build
```

## Step 4: Flash to ESP32

```bash
# Connect your ESP32 via USB, then flash
# Replace /dev/ttyUSB0 with your actual port (Windows: COM3, Mac: /dev/cu.*)
idf.py -p /dev/ttyUSB0 flash monitor
```

The `monitor` command will show you the serial output. You should see:

```
μAPub is now running!
Domain: your-domain.com
Username: mybot
ActivityPub Handle: @mybot@your-domain.com

To follow from Mastodon, search for: @mybot@your-domain.com
```

Press `Ctrl+]` to exit the monitor.

## Step 5: Network Setup

### Option A: Port Forwarding (Recommended for Testing)

1. Find your ESP32's local IP (shown in the serial output)
2. Set up port forwarding on your router:
   - External port: 80
   - Internal IP: `<ESP32-IP>`
   - Internal port: 80
3. Point your domain to your public IP

### Option B: Reverse Proxy (Recommended for Production)

Set up nginx or Caddy on a VPS:

```nginx
# nginx example
server {
    listen 80;
    server_name your-domain.com;

    location / {
        proxy_pass http://<ESP32-IP>;
        proxy_set_header Host $host;
        proxy_set_header X-Real-IP $remote_addr;
    }
}
```

### Option C: Cloudflare Tunnel (Easy Option)

```bash
# On a computer on the same network as ESP32
cloudflared tunnel --url http://<ESP32-IP>:80 --hostname your-domain.com
```

## Step 6: Test Your Instance

### Test WebFinger

```bash
curl "http://your-domain.com/.well-known/webfinger?resource=acct:mybot@your-domain.com"
```

Expected response:
```json
{
  "subject": "acct:mybot@your-domain.com",
  "links": [{
    "rel": "self",
    "type": "application/activity+json",
    "href": "http://your-domain.com/actor"
  }]
}
```

### Test Actor Profile

```bash
curl -H "Accept: application/activity+json" http://your-domain.com/actor
```

### Create a Post

```bash
curl -X POST http://your-domain.com/actor/outbox \
  -H "Content-Type: application/json" \
  -d '{"type":"Note","content":"Hello from my ESP32!"}'
```

## Step 7: Join the Fediverse!

### Follow from Mastodon

1. Open Mastodon (web or app)
2. Click the search icon
3. Search for: `@mybot@your-domain.com`
4. Click "Follow"

Your ESP32 should receive the Follow activity in its inbox!

### Check Followers

```bash
curl http://your-domain.com/actor/followers
```

## Troubleshooting

### WiFi won't connect
- Check SSID and password in `config.h`
- Ensure 2.4GHz WiFi (ESP32 doesn't support 5GHz)
- Check serial monitor for error messages

### Can't access from internet
- Verify domain DNS points to correct IP: `dig your-domain.com`
- Check port forwarding configuration
- Test locally first: `curl http://<ESP32-IP>/`

### Mastodon can't find the account
- Verify WebFinger works: `curl "http://your-domain.com/.well-known/webfinger?resource=acct:mybot@your-domain.com"`
- Check that domain is accessible from internet
- Wait a few minutes for DNS propagation
- Try HTTPS (ActivityPub servers prefer HTTPS)

### Out of memory errors
- Reduce `MAX_ACTIVITIES` in `config.h`
- Reduce `MAX_FOLLOWERS` in `config.h`
- Disable debug logging: `#define ENABLE_DEBUG_LOGGING 0`

## Next Steps

### Enable HTTPS

For production use, you should enable HTTPS. Options:

1. **Reverse proxy with Let's Encrypt** (recommended)
2. **Self-signed certificate** (testing only)
3. **Cloudflare** (automatic HTTPS)

Example with Caddy (automatic HTTPS):

```
your-domain.com {
    reverse_proxy <ESP32-IP>:80
}
```

### Customize Your Bot

Edit `main/main.c` to change behavior:

- Auto-post sensor data
- Respond to mentions
- Post on a schedule
- Monitor followers

### Example: Temperature Bot

```c
void app_main(void) {
    // ... initialization code ...

    while (1) {
        float temp = read_temperature_sensor();
        char msg[280];
        snprintf(msg, sizeof(msg), "Current temperature: %.1f°C", temp);
        uapub_create_note(msg, true);

        vTaskDelay(pdMS_TO_TICKS(3600000));  // Post every hour
    }
}
```

## Resources

- [ActivityPub Spec](https://www.w3.org/TR/activitypub/)
- [ESP-IDF Documentation](https://docs.espressif.com/projects/esp-idf/)
- [Fediverse Network](https://fediverse.party/)

## Getting Help

- Check the [README.md](README.md) for detailed documentation
- Review serial monitor output for error messages
- Test endpoints individually with curl

Happy federating! 🎉
