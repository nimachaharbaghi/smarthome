#!/bin/bash
# ═══════════════════════════════════════════════════════════
#  eHealth Smart Home — Raspberry Pi Setup Script
#  Run this ONCE after cloning the repo.
#  Usage:  chmod +x setup.sh && ./setup.sh
# ═══════════════════════════════════════════════════════════

set -e   # stop on any error

GREEN='\033[0;32m'
BLUE='\033[0;34m'
YELLOW='\033[1;33m'
RED='\033[0;31m'
NC='\033[0m'

log()  { echo -e "${BLUE}[SETUP]${NC} $1"; }
ok()   { echo -e "${GREEN}[  OK ]${NC} $1"; }
warn() { echo -e "${YELLOW}[ WARN]${NC} $1"; }

echo ""
echo "╔══════════════════════════════════════════╗"
echo "║   eHealth Smart Home — Raspberry Pi      ║"
echo "║   One-shot setup script                  ║"
echo "╚══════════════════════════════════════════╝"
echo ""

# ── 1. Update system ─────────────────────────────────────
log "Updating package list..."
sudo apt-get update -qq
ok "Package list updated"

# ── 2. Install Mosquitto MQTT broker ────────────────────
log "Installing Mosquitto..."
sudo apt-get install -y -qq mosquitto mosquitto-clients
sudo systemctl enable mosquitto
ok "Mosquitto installed"

# ── 3. Create MQTT user (nima / nima) ────────────────────
log "Creating MQTT user 'nima'..."
sudo mosquitto_passwd -b /etc/mosquitto/passwd nima nima
ok "MQTT user 'nima' created (password: nima)"

# ── 4. Configure Mosquitto ───────────────────────────────
log "Configuring Mosquitto (ports 1883 + 9001 WebSocket)..."
sudo tee /etc/mosquitto/conf.d/ehealth.conf > /dev/null << 'EOF'
# Standard MQTT — Arduino 1, Node-RED, BLE bridge
listener 1883
allow_anonymous false
password_file /etc/mosquitto/passwd

# WebSocket MQTT — Android PWA
listener 9001
protocol websockets
allow_anonymous false
password_file /etc/mosquitto/passwd
EOF

sudo systemctl restart mosquitto
ok "Mosquitto configured and restarted"

# ── 5. Verify Mosquitto ──────────────────────────────────
if sudo ss -tlnp | grep -q mosquitto; then
  ok "Mosquitto is listening ✓"
else
  warn "Mosquitto does not seem to be running — check: sudo systemctl status mosquitto"
fi

# ── 6. Install Node-RED ──────────────────────────────────
log "Installing Node-RED (this may take a few minutes)..."
bash <(curl -sL https://raw.githubusercontent.com/node-red/linux-installers/master/deb/update-nodejs-and-nodered) --confirm-install --confirm-pi
sudo systemctl enable nodered.service
sudo systemctl start nodered.service
ok "Node-RED installed and started"

# ── 7. Install Node-RED dashboard plugin ────────────────
log "Installing node-red-dashboard..."
cd ~/.node-red
npm install node-red-dashboard --save --silent
sudo systemctl restart nodered.service
ok "node-red-dashboard installed"

# ── 8. Enable Bluetooth ──────────────────────────────────
log "Enabling Bluetooth..."
sudo systemctl enable bluetooth
sudo systemctl start bluetooth
ok "Bluetooth enabled"

# ── 9. Install Python libraries (BLE bridge) ─────────────
log "Installing Python libraries (bleak, paho-mqtt)..."
pip3 install bleak paho-mqtt --break-system-packages -q
ok "Python libraries installed"

# ── 10. Create autostart service for BLE bridge ──────────
log "Creating systemd service for BLE bridge..."

SCRIPT_DIR="$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )"

sudo tee /etc/systemd/system/ehealth-ble.service > /dev/null << EOF
[Unit]
Description=eHealth BLE to MQTT Bridge
After=bluetooth.target mosquitto.service
Wants=bluetooth.target mosquitto.service

[Service]
ExecStart=/usr/bin/python3 ${SCRIPT_DIR}/ble_bridge.py
Restart=always
RestartSec=5
User=${USER}

[Install]
WantedBy=multi-user.target
EOF

sudo systemctl daemon-reload
sudo systemctl enable ehealth-ble.service
ok "BLE bridge service created (starts on boot)"

# ── 11. Create autostart service for mobile app ──────────
log "Creating systemd service for mobile app HTTP server..."

MOBILE_DIR="$(dirname "$SCRIPT_DIR")/mobile_app"

sudo tee /etc/systemd/system/ehealth-app.service > /dev/null << EOF
[Unit]
Description=eHealth Mobile App HTTP Server
After=network.target

[Service]
ExecStart=/usr/bin/python3 -m http.server 8080
WorkingDirectory=${MOBILE_DIR}
Restart=always
User=${USER}

[Install]
WantedBy=multi-user.target
EOF

sudo systemctl daemon-reload
sudo systemctl enable ehealth-app.service
sudo systemctl start ehealth-app.service
ok "Mobile app HTTP server service created (port 8080)"

# ── Done ─────────────────────────────────────────────────
PI_IP=$(hostname -I | awk '{print $1}')
echo ""
echo "╔══════════════════════════════════════════╗"
echo -e "║   ${GREEN}SETUP COMPLETE!${NC}                        ║"
echo "╠══════════════════════════════════════════╣"
echo -e "║  Pi IP address : ${BLUE}${PI_IP}${NC}"
echo -e "║  Node-RED      : ${BLUE}http://${PI_IP}:1880${NC}"
echo -e "║  Dashboard     : ${BLUE}http://${PI_IP}:1880/ui${NC}"
echo -e "║  Mobile app    : ${BLUE}http://${PI_IP}:8080${NC}"
echo "╠══════════════════════════════════════════╣"
echo "║  NEXT STEPS:                             ║"
echo "║  1. Import nodered/flows.json into       ║"
echo "║     Node-RED (http://PI_IP:1880)         ║"
echo "║  2. Set MQTT credentials in broker node  ║"
echo "║     user: nima  /  pass: nima            ║"
echo "║  3. Upload Arduino sketches              ║"
echo "║  4. Open mobile app on Android           ║"
echo "╚══════════════════════════════════════════╝"
echo ""
warn "Reboot recommended: sudo reboot"
