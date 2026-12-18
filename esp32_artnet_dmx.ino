#include <WiFi.h>
#include <WiFiUdp.h>

#define DMX_TX_PIN 25
#define DMX_EN_PIN 26

#define ARTNET_UNIVERSE 0
#define ARTNET_PORT 6454
#define NODE_SHORT_NAME "ESP32 DMX Node"
#define NODE_LONG_NAME "ESP32 Art-Net to DMX512 Node"

#define USE_STA 0
const char* sta_ssid = "YOUR_WIFI_NAME";
const char* sta_password = "YOUR_WIFI_PASSWORD";

const char* ap_ssid = "STAGE_DMX_NODE";
const char* ap_password = "dmxpassword123";
IPAddress local_ip(192, 168, 4, 1);
IPAddress gateway(192, 168, 4, 1);
IPAddress subnet(255, 255, 255, 0);

HardwareSerial dmxSerial(2);
WiFiUDP artnetUdp;

byte dmxBuffer[513];
unsigned long lastDMXSend = 0;

void sendDMXFrame() {
  digitalWrite(DMX_EN_PIN, HIGH);

  dmxSerial.begin(90000, SERIAL_8N2, -1, DMX_TX_PIN);
  dmxSerial.write((uint8_t)0x00);
  dmxSerial.flush();

  dmxSerial.begin(250000, SERIAL_8N2, -1, DMX_TX_PIN);
  dmxSerial.write(dmxBuffer, 513);
  dmxSerial.flush();
}

static uint16_t read16le(const byte* p) {
  return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint16_t read16be(const byte* p) {
  return ((uint16_t)p[0] << 8) | (uint16_t)p[1];
}

IPAddress nodeIP() {
#if USE_STA
  return WiFi.localIP();
#else
  return WiFi.softAPIP();
#endif
}

void sendArtPollReply(IPAddress to, uint16_t toPort) {
  byte r[239];
  memset(r, 0, sizeof(r));

  memcpy(r, "Art-Net\0", 8);
  r[8] = 0x00;
  r[9] = 0x21;

  IPAddress ip = nodeIP();
  r[10] = ip[0];
  r[11] = ip[1];
  r[12] = ip[2];
  r[13] = ip[3];

  r[14] = (byte)(ARTNET_PORT & 0xFF);
  r[15] = (byte)((ARTNET_PORT >> 8) & 0xFF);
  r[16] = 0;
  r[17] = 14;

  r[18] = (byte)((ARTNET_UNIVERSE >> 8) & 0x7F);
  r[19] = (byte)((ARTNET_UNIVERSE >> 4) & 0x0F);
  r[20] = 0x00;
  r[21] = 0xFF;
  r[22] = 0;
  r[23] = 0x00;
  r[24] = 0x00;
  r[25] = 0x00;

  strncpy((char*)(r + 26), NODE_SHORT_NAME, 17);
  strncpy((char*)(r + 44), NODE_LONG_NAME, 63);
  snprintf((char*)(r + 108), 64, "#0001 [%04d] OK", ARTNET_UNIVERSE);

  r[172] = 0;
  r[173] = 1;
  r[174] = 0x80;
  r[182] = 0x80;
  r[186] = 0x00;
  r[190] = (byte)(ARTNET_UNIVERSE & 0x0F);

  r[200] = 0x00;
  uint8_t mac[6];
  WiFi.macAddress(mac);
  memcpy(r + 201, mac, 6);

  r[207] = ip[0];
  r[208] = ip[1];
  r[209] = ip[2];
  r[210] = ip[3];
  r[211] = 0;
  r[212] = 0x08;

  artnetUdp.beginPacket(to, toPort);
  artnetUdp.write(r, sizeof(r));
  artnetUdp.endPacket();

  if (toPort != ARTNET_PORT) {
    artnetUdp.beginPacket(to, ARTNET_PORT);
    artnetUdp.write(r, sizeof(r));
    artnetUdp.endPacket();
  }
}

void processArtNet() {
  for (int n = 0; n < 6; n++) {
    int packetSize = artnetUdp.parsePacket();
    if (packetSize <= 0) {
      return;
    }

    byte buf[600];
    int len = artnetUdp.read(buf, sizeof(buf));
    if (len < 10 || memcmp(buf, "Art-Net\0", 8) != 0) {
      continue;
    }

    uint16_t opcode = read16le(buf + 8);

    if (opcode == 0x5000 && len >= 18) {
      uint16_t universe = ((uint16_t)buf[15] << 8) | (uint16_t)buf[14];
      uint16_t dataLen = read16be(buf + 16);
      if (dataLen > 512) {
        dataLen = 512;
      }
      if (len < 18 + (int)dataLen) {
        dataLen = len - 18;
      }
      if (universe == ARTNET_UNIVERSE) {
        for (uint16_t i = 0; i < dataLen; i++) {
          dmxBuffer[i + 1] = buf[18 + i];
        }
      }
    } else if (opcode == 0x2000) {
      sendArtPollReply(artnetUdp.remoteIP(), artnetUdp.remotePort());
    }
  }
}

void processUSBSerial() {
  static enum { WAIT_D, WAIT_M, WAIT_X, WAIT_COLON, READ_DATA } state = WAIT_D;
  static int bytesRead = 0;

  while (Serial.available() > 0) {
    byte b = Serial.read();

    switch (state) {
      case WAIT_D:
        if (b == 'D') state = WAIT_M;
        break;
      case WAIT_M:
        if (b == 'M') state = WAIT_X;
        else if (b == 'D') state = WAIT_M;
        else state = WAIT_D;
        break;
      case WAIT_X:
        if (b == 'X') state = WAIT_COLON;
        else if (b == 'D') state = WAIT_M;
        else state = WAIT_D;
        break;
      case WAIT_COLON:
        if (b == ':') {
          state = READ_DATA;
          bytesRead = 0;
        } else if (b == 'D') {
          state = WAIT_M;
        } else {
          state = WAIT_D;
        }
        break;
      case READ_DATA:
        dmxBuffer[bytesRead + 1] = b;
        bytesRead++;
        if (bytesRead >= 512) {
          state = WAIT_D;
        }
        break;
    }
  }
}

void setup() {
  Serial.begin(500000);

  pinMode(DMX_EN_PIN, OUTPUT);
  digitalWrite(DMX_EN_PIN, HIGH);

  memset(dmxBuffer, 0, sizeof(dmxBuffer));
  dmxBuffer[0] = 0x00;

  dmxSerial.begin(250000, SERIAL_8N2, -1, DMX_TX_PIN);

#if USE_STA
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.begin(sta_ssid, sta_password);

  unsigned long wifiStart = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - wifiStart < 15000) {
    delay(250);
  }
  Serial.print("Art-Net node IP: ");
  Serial.println(WiFi.localIP());
#else
  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(local_ip, gateway, subnet);
  WiFi.softAP(ap_ssid, ap_password);
  WiFi.setSleep(false);
  Serial.print("Art-Net AP IP: ");
  Serial.println(WiFi.softAPIP());
#endif

  artnetUdp.begin(ARTNET_PORT);
}

void loop() {
  processUSBSerial();
  processArtNet();

  unsigned long now = millis();
  if (now - lastDMXSend >= 28) {
    lastDMXSend = now;
    sendDMXFrame();
  }
}
