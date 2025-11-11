#!/bin/bash
# μAPub Endpoint Testing Script
#
# Usage: ./test_endpoints.sh <domain>
# Example: ./test_endpoints.sh example.com

DOMAIN=${1:-"localhost"}
USERNAME=${2:-"esp32bot"}

echo "======================================"
echo "μAPub Endpoint Testing"
echo "======================================"
echo "Domain: $DOMAIN"
echo "Username: $USERNAME"
echo ""

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

function test_endpoint() {
    local name=$1
    local url=$2
    local method=${3:-GET}
    local data=$4
    local content_type=${5:-"application/json"}

    echo "─────────────────────────────────────"
    echo "Testing: $name"
    echo "URL: $url"
    echo "Method: $method"

    if [ "$method" = "GET" ]; then
        response=$(curl -s -w "\n%{http_code}" "$url" -H "Accept: $content_type")
    else
        response=$(curl -s -w "\n%{http_code}" -X "$method" "$url" \
            -H "Content-Type: $content_type" \
            -d "$data")
    fi

    http_code=$(echo "$response" | tail -n1)
    body=$(echo "$response" | sed '$d')

    if [ "$http_code" -ge 200 ] && [ "$http_code" -lt 300 ]; then
        echo -e "${GREEN}✓ Success (HTTP $http_code)${NC}"
        echo "$body" | jq '.' 2>/dev/null || echo "$body"
    else
        echo -e "${RED}✗ Failed (HTTP $http_code)${NC}"
        echo "$body"
    fi
    echo ""
}

# Test 1: Root endpoint
test_endpoint \
    "Root (HTML info page)" \
    "http://$DOMAIN/" \
    "GET" \
    "" \
    "text/html"

# Test 2: WebFinger
test_endpoint \
    "WebFinger Discovery" \
    "http://$DOMAIN/.well-known/webfinger?resource=acct:$USERNAME@$DOMAIN" \
    "GET" \
    "" \
    "application/jrd+json"

# Test 3: Actor Profile
test_endpoint \
    "Actor Profile" \
    "http://$DOMAIN/actor" \
    "GET" \
    "" \
    "application/activity+json"

# Test 4: Outbox (GET)
test_endpoint \
    "Outbox (GET activities)" \
    "http://$DOMAIN/actor/outbox" \
    "GET" \
    "" \
    "application/activity+json"

# Test 5: Followers
test_endpoint \
    "Followers Collection" \
    "http://$DOMAIN/actor/followers" \
    "GET" \
    "" \
    "application/activity+json"

# Test 6: Create Note (POST to Outbox)
test_endpoint \
    "Create Note (POST to Outbox)" \
    "http://$DOMAIN/actor/outbox" \
    "POST" \
    '{"type":"Note","content":"Test post from testing script!"}' \
    "application/json"

# Test 7: Verify Note was created (GET Outbox again)
echo "─────────────────────────────────────"
echo "Verifying Note was created..."
sleep 1
test_endpoint \
    "Outbox (verify new post)" \
    "http://$DOMAIN/actor/outbox" \
    "GET" \
    "" \
    "application/activity+json"

# Test 8: Send Follow activity to Inbox
test_endpoint \
    "Send Follow to Inbox" \
    "http://$DOMAIN/actor/inbox" \
    "POST" \
    "{\"@context\":\"https://www.w3.org/ns/activitystreams\",\"type\":\"Follow\",\"actor\":\"https://mastodon.social/users/testuser\",\"object\":\"http://$DOMAIN/actor\"}" \
    "application/activity+json"

# Test 9: Check followers after Follow
echo "─────────────────────────────────────"
echo "Checking followers list after Follow..."
sleep 1
test_endpoint \
    "Followers (verify Follow processed)" \
    "http://$DOMAIN/actor/followers" \
    "GET" \
    "" \
    "application/activity+json"

# Summary
echo "======================================"
echo "Testing Complete!"
echo "======================================"
echo ""
echo "Next steps:"
echo "1. Verify all tests passed (green checkmarks)"
echo "2. Try following from Mastodon: @$USERNAME@$DOMAIN"
echo "3. Check ESP32 serial monitor for logs"
echo ""
echo "Common issues:"
echo "- Connection refused: ESP32 not running or wrong IP"
echo "- 404 errors: Check endpoint URLs"
echo "- Timeout: Check network connectivity"
echo ""
