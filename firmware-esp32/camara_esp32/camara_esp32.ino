/* ============================================================================
 * Câmara Térmica IoT — Firmware ESP32 (Gateway UART <-> Wi-Fi / MQTT)
 * Disciplina: Sistemas Embarcados I (ELE15942) — Projeto C
 *
 * Conexão física na maquete (UART2 @ 38400 bps):
 *   GPIO16 (RX2) <- Divisor 1k/2,2k <- Arduino Uno D1 (TX)
 *   GPIO17 (TX2) -> Arduino Uno D0 (RX)
 *   GND          -- Arduino Uno GND
 *
 * Em bancada sem fios (USB):
 *   Aceita frames "T,...*CS" pela Serial USB (115200 bps) via tools/usb_bridge.py
 *   e espelha comandos para o ATmega com prefixo "ATMEGA_TX:".
 *
 * Comandos via Serial USB (115200 bps):
 *   WIFI,<ssid>,<senha>             -> salva Wi-Fi WPA2-PSK na NVS e reconecta
 *   WIFI_ENT,<ssid>,<user>,<senha>  -> salva Wi-Fi WPA2-Enterprise (PEAP) na NVS
 *   BROKER,<host>,<port>            -> altera broker MQTT na NVS
 *   TOPIC,<prefixo>                 -> altera prefixo dos tópicos MQTT na NVS
 *   STATUS                          -> exibe estado atual (Wi-Fi, IP, MQTT, telemetria)
 *   WIFI_CLEAR                      -> limpa NVS de Wi-Fi
 * ============================================================================ */

#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#if __has_include("esp_eap_client.h")
#include "esp_eap_client.h"
#define CAMARA_HAS_EAP_CLIENT 1
#elif __has_include("esp_wpa2.h")
#include "esp_wpa2.h"
#define CAMARA_HAS_EAP_CLIENT 0
#endif

#if __has_include("secrets.h")
#include "secrets.h"
#endif

#ifndef DEFAULT_WIFI_SSID
#define DEFAULT_WIFI_SSID ""
#endif
#ifndef DEFAULT_WIFI_USER
#define DEFAULT_WIFI_USER ""
#endif
#ifndef DEFAULT_WIFI_PASS
#define DEFAULT_WIFI_PASS ""
#endif
#ifndef DEFAULT_MQTT_HOST
#define DEFAULT_MQTT_HOST "broker.emqx.io"
#endif
#ifndef DEFAULT_MQTT_PORT
#define DEFAULT_MQTT_PORT 1883
#endif
#ifndef DEFAULT_TOPIC_PREFIX
#define DEFAULT_TOPIC_PREFIX "semb2026/camara-termica-roxo-rezende"
#endif

static const int PIN_UART2_RX   = 16;
static const int PIN_UART2_TX   = 17;
static const int PIN_STATUS_LED = 2;

static const uint32_t ATMEGA_BAUD = 38400;
static const uint32_t USB_BAUD    = 115200;

Preferences  prefs;
WiFiClient   wifiClient;
PubSubClient mqtt(wifiClient);

String cfgSsid;
String cfgUser;
String cfgPass;
String cfgBroker;
uint16_t cfgPort = DEFAULT_MQTT_PORT;
String cfgTopicPrefix;

String topicTelemetry;
String topicCmd;
String topicStatus;
String clientId;

String uart2Line;
String usbLine;

unsigned long lastWifiAttemptMs  = 0;
unsigned long lastMqttAttemptMs  = 0;
unsigned long lastTelemetryRxMs  = 0;
unsigned long lastLedToggleMs    = 0;
bool ledState                    = false;
bool wifiWasConnected            = false;
bool enterpriseActive            = false;
uint32_t telemetryCount          = 0;

/* ---------------- Protocolo NMEA-style (checksum XOR *XX) ---------------- */

static uint8_t calcChecksum(const String &payload) {
    uint8_t cs = 0;
    for (size_t i = 0; i < payload.length(); i++) {
        cs ^= static_cast<uint8_t>(payload[i]);
    }
    return cs;
}

static bool verifyAndStripChecksum(String &line) {
    line.trim();
    if (line.length() == 0) return false;
    int star = line.lastIndexOf('*');
    if (star >= 0) {
        if (line.length() != static_cast<size_t>(star + 3)) return false;
        String hexStr = line.substring(star + 1);
        char *endPtr = nullptr;
        long expected = strtol(hexStr.c_str(), &endPtr, 16);
        if (endPtr == hexStr.c_str() || *endPtr != '\0') return false;
        String payload = line.substring(0, star);
        if (calcChecksum(payload) != static_cast<uint8_t>(expected)) return false;
        line = payload;
    }
    return true;
}

static void sendToAtmega(const String &payload) {
    uint8_t cs = calcChecksum(payload);
    char suffix[6];
    snprintf(suffix, sizeof(suffix), "*%02X\n", cs);
    String frame = payload + suffix;

    /* Envia pela UART2 (maquete física) */
    Serial2.print(frame);
    /* Espelha na USB para tools/usb_bridge.py (bancada sem fios) */
    Serial.print("ATMEGA_TX:");
    Serial.print(frame);
}

/* ---------------- Parse de Telemetria ATmega -> JSON MQTT ---------------- */

static bool splitCsv(const String &line, String fields[], int maxFields, int &outCount) {
    outCount = 0;
    int start = 0;
    while (outCount < maxFields) {
        int comma = line.indexOf(',', start);
        if (comma < 0) {
            fields[outCount++] = line.substring(start);
            break;
        }
        fields[outCount++] = line.substring(start, comma);
        start = comma + 1;
    }
    return outCount > 0;
}

static void handleAtmegaFrame(String line) {
    if (!verifyAndStripChecksum(line)) {
        Serial.println("[ATMEGA] Frame descartado (checksum inválido)");
        return;
    }

    if (line.startsWith("ACK,") || line.startsWith("ERR,")) {
        Serial.print("[ATMEGA] ");
        Serial.println(line);
        return;
    }

    if (!line.startsWith("T,")) {
        return;
    }

    /* T,temp,sp,err,P,I,D,cooler,door,kp,ki,kd,sim,fault,warn,rpm,servo_deg,servo_pend (18 campos)
     * temp = LM35 (A0), warn = bit 0x08 cooler parado, rpm = tacômetro,
     * servo_deg = ângulo estimado do servo (soma dos passos, 0..359),
     * servo_pend = passos ainda não concluídos (com sinal) */
    String f[19];
    int n = 0;
    splitCsv(line, f, 19, n);
    if (n < 18) {
        Serial.println("[ATMEGA] Frame T incompleto");
        return;
    }

    lastTelemetryRxMs = millis();
    telemetryCount++;

    JsonDocument doc;
    doc["temp"]     = f[1].toFloat();
    doc["sp"]       = f[2].toFloat();
    doc["err"]      = f[3].toFloat();
    doc["p"]        = f[4].toFloat();
    doc["i"]        = f[5].toFloat();
    doc["d"]        = f[6].toFloat();
    doc["cooler"]   = f[7].toInt();
    doc["door"]     = f[8].toInt();
    doc["kp"]       = f[9].toFloat();
    doc["ki"]       = f[10].toFloat();
    doc["kd"]       = f[11].toFloat();
    doc["sim"]      = f[12].toInt();
    doc["fault"]    = f[13].toInt(); /* 0 OK, 1 falha LM35, 2 sobretemperatura */
    doc["warn"]     = f[14].toInt(); /* 0x08 cooler parado */
    doc["rpm"]      = f[15].toInt();
    doc["servo_deg"]  = f[16].toInt();
    doc["servo_pend"] = f[17].toInt();
    doc["rssi"]     = (WiFi.status() == WL_CONNECTED) ? WiFi.RSSI() : 0;
    doc["uptime_s"] = millis() / 1000UL;

    char jsonBuf[448];
    size_t len = serializeJson(doc, jsonBuf, sizeof(jsonBuf));

    if (mqtt.connected()) {
        mqtt.publish(topicTelemetry.c_str(), jsonBuf, len);
    }
}

/* ---------------- Callback MQTT (Dashboard Web -> ATmega) ---------------- */

static void onMqttMessage(char *topic, byte *payload, unsigned int length) {
    (void)topic;
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, payload, length);
    if (err) {
        Serial.print("[MQTT] JSON inválido: ");
        Serial.println(err.c_str());
        return;
    }

    Serial.print("[MQTT] CMD recebido: ");
    serializeJson(doc, Serial);
    Serial.println();

    /* Se vierem todos os 4 parâmetros PID, envia atomicamente */
    if (doc["kp"].is<float>() && doc["ki"].is<float>() &&
        doc["kd"].is<float>() && doc["sp"].is<float>()) {
        char cmd[80];
        snprintf(cmd, sizeof(cmd), "SET,PID,%.2f,%.2f,%.2f,%.2f",
                 doc["kp"].as<float>(),
                 doc["ki"].as<float>(),
                 doc["kd"].as<float>(),
                 doc["sp"].as<float>());
        sendToAtmega(String(cmd));
    } else {
        if (doc["kp"].is<float>()) {
            char cmd[32];
            snprintf(cmd, sizeof(cmd), "SET,KP,%.2f", doc["kp"].as<float>());
            sendToAtmega(String(cmd));
        }
        if (doc["ki"].is<float>()) {
            char cmd[32];
            snprintf(cmd, sizeof(cmd), "SET,KI,%.2f", doc["ki"].as<float>());
            sendToAtmega(String(cmd));
        }
        if (doc["kd"].is<float>()) {
            char cmd[32];
            snprintf(cmd, sizeof(cmd), "SET,KD,%.2f", doc["kd"].as<float>());
            sendToAtmega(String(cmd));
        }
        if (doc["sp"].is<float>()) {
            char cmd[32];
            snprintf(cmd, sizeof(cmd), "SET,SP,%.2f", doc["sp"].as<float>());
            sendToAtmega(String(cmd));
        }
    }

    if (doc["sim"].is<int>() || doc["sim"].is<bool>()) {
        int v = doc["sim"].as<int>() ? 1 : 0;
        sendToAtmega(String("SET,SIM,") + String(v));
    }
    if (doc["door"].is<int>() || doc["door"].is<bool>()) {
        int v = doc["door"].as<int>() ? 1 : 0;
        sendToAtmega(String("SET,DOOR,") + String(v));
    }
    if (doc["servo_step"].is<int>() || doc["servo_step"].is<float>()) {
        /* Passos manuais do servo (setas do dashboard): o sinal é o sentido */
        int v = (int)lroundf(doc["servo_step"].as<float>());
        if (v < -36) v = -36;
        if (v > 36) v = 36;
        if (v != 0) sendToAtmega(String("SET,SERVO_STEP,") + String(v));
    }
    if (doc["reset_i"].as<bool>()) {
        sendToAtmega("RESET_I");
    }
    if (doc["save"].as<bool>()) {
        sendToAtmega("SAVE");
    }
}

/* ---------------- Configuração NVS e CLI pela Serial USB ----------------- */

static void rebuildTopics() {
    topicTelemetry = cfgTopicPrefix + "/telemetry";
    topicCmd       = cfgTopicPrefix + "/cmd";
    topicStatus    = cfgTopicPrefix + "/status";
}

static bool isEnterpriseWifi() {
    return cfgUser.length() > 0;
}

static void clearEnterpriseState() {
    if (!enterpriseActive) return;
#if defined(CAMARA_HAS_EAP_CLIENT) && CAMARA_HAS_EAP_CLIENT
    esp_wifi_sta_enterprise_disable();
    esp_eap_client_clear_identity();
    esp_eap_client_clear_username();
    esp_eap_client_clear_password();
#elif defined(CAMARA_HAS_EAP_CLIENT)
    esp_wifi_sta_wpa2_ent_disable();
    esp_wifi_sta_wpa2_ent_clear_identity();
    esp_wifi_sta_wpa2_ent_clear_username();
    esp_wifi_sta_wpa2_ent_clear_password();
#endif
    enterpriseActive = false;
}

static void disconnectWifiLink() {
    mqtt.disconnect();
    WiFi.disconnect(true);
    clearEnterpriseState();
    wifiWasConnected = false;
}

static void loadConfig() {
    prefs.begin("camara", false);
    cfgSsid        = prefs.getString("ssid", DEFAULT_WIFI_SSID);
    cfgUser        = prefs.getString("user", DEFAULT_WIFI_USER);
    cfgPass        = prefs.getString("pass", DEFAULT_WIFI_PASS);
    cfgBroker      = prefs.getString("broker", DEFAULT_MQTT_HOST);
    cfgPort        = prefs.getUShort("port", DEFAULT_MQTT_PORT);
    cfgTopicPrefix = prefs.getString("topic", DEFAULT_TOPIC_PREFIX);
    rebuildTopics();
}

static void printStatus() {
    Serial.println("========== STATUS ESP32 CAMARA TERMICA ==========");
    Serial.print("Wi-Fi SSID : "); Serial.println(cfgSsid.length() ? cfgSsid : "(nao configurado)");
    Serial.print("Wi-Fi Auth : ");
    if (isEnterpriseWifi()) {
        Serial.print("WPA2-Enterprise (PEAP) user=");
        Serial.println(cfgUser);
    } else {
        Serial.println("WPA2-PSK");
    }
    Serial.print("Wi-Fi Link : ");
    if (WiFi.status() == WL_CONNECTED) {
        Serial.print("CONECTADO IP="); Serial.print(WiFi.localIP());
        Serial.print(" RSSI="); Serial.print(WiFi.RSSI()); Serial.println(" dBm");
    } else {
        Serial.println("DESCONECTADO");
    }
    Serial.print("MQTT Broker: "); Serial.print(cfgBroker); Serial.print(":"); Serial.println(cfgPort);
    Serial.print("MQTT Link  : "); Serial.println(mqtt.connected() ? "CONECTADO" : "DESCONECTADO");
    Serial.print("Topico Tel : "); Serial.println(topicTelemetry);
    Serial.print("Topico Cmd : "); Serial.println(topicCmd);
    Serial.print("Frames RX  : "); Serial.println(telemetryCount);
    Serial.println("=================================================");
}

static void handleUsbCommand(String line) {
    line.trim();
    if (line.length() == 0) return;

    /* Se vier frame de telemetria/ACK do usb_bridge.py, encaminha pro parser */
    if (line.startsWith("T,") || line.startsWith("ACK,") || line.startsWith("ERR,")) {
        handleAtmegaFrame(line);
        return;
    }

    if (line == "STATUS") {
        printStatus();
        return;
    }

    if (line == "PING_ATMEGA") {
        sendToAtmega("PING");
        return;
    }

    if (line == "WIFI_CLEAR") {
        prefs.remove("ssid");
        prefs.remove("user");
        prefs.remove("pass");
        cfgSsid = "";
        cfgUser = "";
        cfgPass = "";
        disconnectWifiLink();
        Serial.println("[CFG] Credenciais Wi-Fi apagadas.");
        return;
    }

    if (line.startsWith("WIFI_ENT,")) {
        int c1 = line.indexOf(',');
        int c2 = line.indexOf(',', c1 + 1);
        int c3 = (c2 >= 0) ? line.indexOf(',', c2 + 1) : -1;
        if (c2 < 0 || c3 < 0) {
            Serial.println("[CFG] Uso: WIFI_ENT,<ssid>,<usuario>,<senha>");
            return;
        }
        String newSsid = line.substring(c1 + 1, c2);
        String newUser = line.substring(c2 + 1, c3);
        String newPass = line.substring(c3 + 1);
        if (newSsid.length() == 0 || newUser.length() == 0 || newPass.length() == 0) {
            Serial.println("[CFG] Uso: WIFI_ENT,<ssid>,<usuario>,<senha>");
            return;
        }
        cfgSsid = newSsid;
        cfgUser = newUser;
        cfgPass = newPass;
        prefs.putString("ssid", cfgSsid);
        prefs.putString("user", cfgUser);
        prefs.putString("pass", cfgPass);
        Serial.print("[CFG] Wi-Fi Enterprise salvo: ");
        Serial.print(cfgSsid);
        Serial.print(" (user=");
        Serial.print(cfgUser);
        Serial.println(")");
        disconnectWifiLink();
        lastWifiAttemptMs = 0;
        return;
    }

    if (line.startsWith("WIFI,")) {
        int c1 = line.indexOf(',');
        int c2 = line.indexOf(',', c1 + 1);
        if (c2 < 0) {
            Serial.println("[CFG] Uso: WIFI,<ssid>,<senha>");
            return;
        }
        String newSsid = line.substring(c1 + 1, c2);
        if (newSsid.length() == 0) {
            Serial.println("[CFG] Uso: WIFI,<ssid>,<senha>");
            return;
        }
        cfgSsid = newSsid;
        cfgUser = "";
        cfgPass = line.substring(c2 + 1);
        prefs.putString("ssid", cfgSsid);
        prefs.remove("user");
        prefs.putString("pass", cfgPass);
        Serial.print("[CFG] Wi-Fi salvo: ");
        Serial.println(cfgSsid);
        disconnectWifiLink();
        lastWifiAttemptMs = 0;
        return;
    }

    if (line.startsWith("BROKER,")) {
        int c1 = line.indexOf(',');
        int c2 = line.indexOf(',', c1 + 1);
        if (c2 < 0) {
            Serial.println("[CFG] Uso: BROKER,<host>,<porta>");
            return;
        }
        cfgBroker = line.substring(c1 + 1, c2);
        cfgPort   = static_cast<uint16_t>(line.substring(c2 + 1).toInt());
        prefs.putString("broker", cfgBroker);
        prefs.putUShort("port", cfgPort);
        mqtt.disconnect();
        mqtt.setServer(cfgBroker.c_str(), cfgPort);
        Serial.printf("[CFG] Broker salvo: %s:%u\n", cfgBroker.c_str(), cfgPort);
        return;
    }

    if (line.startsWith("TOPIC,")) {
        cfgTopicPrefix = line.substring(6);
        cfgTopicPrefix.trim();
        prefs.putString("topic", cfgTopicPrefix);
        rebuildTopics();
        mqtt.disconnect();
        Serial.print("[CFG] Prefixo salvo: ");
        Serial.println(cfgTopicPrefix);
        return;
    }

    /* Permite mandar comandos SET,... direto pelo USB para teste */
    if (line.startsWith("SET,") || line == "SAVE" || line == "RESET_I" || line == "PING") {
        sendToAtmega(line);
        return;
    }

    /* Fragmento de frame NMEA truncado: descarta silenciosamente */
    if (line.indexOf('*') >= 0) {
        return;
    }

    Serial.print("[CLI] Comando desconhecido: ");
    Serial.println(line);
}

/* ---------------- Rede (não-bloqueante) ---------------- */

static void maintainNetwork() {
    unsigned long now = millis();

    if (cfgSsid.length() == 0) {
        return;
    }

    if (WiFi.status() != WL_CONNECTED) {
        if (wifiWasConnected) {
            wifiWasConnected = false;
            Serial.println("[WIFI] Conexao perdida.");
        }
        unsigned long retryIntervalMs = isEnterpriseWifi() ? 20000UL : 15000UL;
        if (lastWifiAttemptMs == 0 || (now - lastWifiAttemptMs) >= retryIntervalMs) {
            bool isRetry = (lastWifiAttemptMs != 0);
            lastWifiAttemptMs = now;
            WiFi.mode(WIFI_STA);
            if (isRetry) {
                WiFi.disconnect(false);
            }
            clearEnterpriseState();
            if (isEnterpriseWifi()) {
                Serial.print("[WIFI] Conectando (WPA2-Enterprise PEAP) em ");
                Serial.print(cfgSsid);
                Serial.print(" como ");
                Serial.println(cfgUser);
#if defined(CAMARA_HAS_EAP_CLIENT) && CAMARA_HAS_EAP_CLIENT
                esp_eap_client_set_disable_time_check(true);
#endif
                enterpriseActive = true;
                WiFi.begin(cfgSsid.c_str(), WPA2_AUTH_PEAP,
                           cfgUser.c_str(), cfgUser.c_str(), cfgPass.c_str());
            } else {
                Serial.print("[WIFI] Conectando em ");
                Serial.println(cfgSsid);
                WiFi.begin(cfgSsid.c_str(), cfgPass.c_str());
            }
        }
        return;
    }

    if (!wifiWasConnected) {
        wifiWasConnected = true;
        Serial.print("[WIFI] Conectado! IP=");
        Serial.print(WiFi.localIP());
        Serial.print(" RSSI=");
        Serial.print(WiFi.RSSI());
        Serial.println(" dBm");
    }

    if (!mqtt.connected()) {
        if (lastMqttAttemptMs == 0 || (now - lastMqttAttemptMs) >= 5000UL) {
            lastMqttAttemptMs = now;
            mqtt.setServer(cfgBroker.c_str(), cfgPort);
            Serial.printf("[MQTT] Conectando em %s:%u ...\n", cfgBroker.c_str(), cfgPort);
            if (mqtt.connect(clientId.c_str(),
                             topicStatus.c_str(), 1, true, "offline")) {
                Serial.println("[MQTT] Conectado!");
                mqtt.publish(topicStatus.c_str(), "online", true);
                mqtt.subscribe(topicCmd.c_str());
                Serial.print("[MQTT] Assinado: ");
                Serial.println(topicCmd);
            } else {
                Serial.print("[MQTT] Falha rc=");
                Serial.println(mqtt.state());
            }
        }
    } else {
        mqtt.loop();
    }
}

static void updateStatusLed() {
    unsigned long now = millis();
    if (mqtt.connected() && (millis() - lastTelemetryRxMs) < 3000UL && telemetryCount > 0) {
        digitalWrite(PIN_STATUS_LED, HIGH);
        return;
    }
    unsigned long interval = mqtt.connected() ? 1000UL : 200UL;
    if (now - lastLedToggleMs >= interval) {
        lastLedToggleMs = now;
        ledState = !ledState;
        digitalWrite(PIN_STATUS_LED, ledState ? HIGH : LOW);
    }
}

void setup() {
    pinMode(PIN_STATUS_LED, OUTPUT);
    digitalWrite(PIN_STATUS_LED, LOW);

    Serial.setRxBufferSize(1024);
    Serial2.setRxBufferSize(1024);
    Serial.begin(USB_BAUD);
    Serial2.begin(ATMEGA_BAUD, SERIAL_8N1, PIN_UART2_RX, PIN_UART2_TX);

    uint64_t mac = ESP.getEfuseMac();
    char idBuf[32];
    snprintf(idBuf, sizeof(idBuf), "camara-esp32-%04X", static_cast<uint16_t>(mac & 0xFFFF));
    clientId = String(idBuf);

    loadConfig();
    mqtt.setBufferSize(512);
    mqtt.setCallback(onMqttMessage);

    delay(300);
    Serial.println("\n[BOOT] ESP32 Camara Termica IoT v2.0 pronto.");
    Serial.println("[BOOT] Comandos: STATUS, WIFI,<ssid>,<senha> ou WIFI_ENT,<ssid>,<user>,<senha>.");
    printStatus();
}

void loop() {
    /* Leitura não-bloqueante da UART2 (ATmega físico) */
    while (Serial2.available()) {
        char c = static_cast<char>(Serial2.read());
        if (c == '\r') continue;
        if (c == '\n') {
            if (uart2Line.length() > 0) {
                handleAtmegaFrame(uart2Line);
                uart2Line = "";
            }
        } else if (uart2Line.length() < 160) {
            uart2Line += c;
        } else {
            uart2Line = "";
        }
    }

    /* Leitura não-bloqueante da Serial USB (CLI + bridge de bancada) */
    while (Serial.available()) {
        char c = static_cast<char>(Serial.read());
        if (c == '\r') continue;
        if (c == '\n') {
            if (usbLine.length() > 0) {
                handleUsbCommand(usbLine);
                usbLine = "";
            }
        } else if (usbLine.length() < 160) {
            usbLine += c;
        } else {
            usbLine = "";
        }
    }

    maintainNetwork();
    updateStatusLed();
}
