#include <PubSubClient.h>
#include <WiFi.h>
#include <PID_v1_bc.h>
#include <max6675.h>

// ---------------------- MAX6675 -------------------------
int thermoDO = 19;
int thermoCS = 5;
int thermoCLK = 18;
MAX6675 thermocouple(thermoCLK, thermoCS, thermoDO);

// ---------------------- RELÉ -----------------------------
int outputPin = 4;

// ---------------------- WIFI -----------------------------
const char* ssid = "WifiGuimares";
const char* password = "guimares@2024";

// ---------------------- MQTT -----------------------------
const char* mqtt_server = "192.168.1.74";
const int   mqtt_port   = 1883;
const char* mqtt_leitura_topic  = "termocentro_leitura";
const char* mqtt_target_topic   = "termocentro_target";
const char* mqtt_status_topic   = "termocentro_status";
const char* mqtt_logs_topic     = "termocentro_logs";

WiFiClient espClient;
PubSubClient client(espClient);

// ---------------------- PID -----------------------------
double Setpoint = 0.0, Input, Output;
double Kp = 0.65, Ki = 0.32, Kd = 1.5;
PID myPID(&Input, &Output, &Setpoint, Kp, Ki, Kd, DIRECT);

// ---------------------- Segurança ------------------------
unsigned long lastPublishTime = 0;
unsigned long lastMQTTActivity = 0;
unsigned long publishInterval = 1000;

bool safeMode = false;

// ----------------------------------------------------------
void logMQTT(String msg) {
    client.publish(mqtt_logs_topic, msg.c_str());
}

// ----------------------------------------------------------
void enterSafeMode(String reason) {
    safeMode = true;
    digitalWrite(outputPin, LOW);

    logMQTT("MODO DE SEGURANÇA: " + reason);

    String status = "{\"ligado\": false, \"funcionando\": false}";
    client.publish(mqtt_status_topic, status.c_str());
}

// ----------------------------------------------------------
void setup_wifi() {
    WiFi.begin(ssid, password);
    while (WiFi.status() != WL_CONNECTED) delay(300);
}

// ----------------------------------------------------------
void reconnect_mqtt() {
    while (!client.connected()) {
        if (client.connect("ESP32-Termocentro")) {
            client.subscribe(mqtt_target_topic);
            client.subscribe(mqtt_logs_topic);

            logMQTT("ESP32 reconectado ao MQTT.");
        } else {
            delay(800);
        }
    }
}

// ----------------------------------------------------------
void mqttCallback(char* topic, byte* payload, unsigned int len) {
    payload[len] = '\0';
    String msg = (char*)payload;

    lastMQTTActivity = millis(); // atividade válida

    // ---- Ajuste de setpoint ----
    if (strcmp(topic, mqtt_target_topic) == 0) {
        Setpoint = msg.toDouble();
        logMQTT("Novo setpoint: " + String(Setpoint));
    }

    // ---- Mensagens da interface ----
    if (strcmp(topic, mqtt_logs_topic) == 0) {
        String lower = msg;
        lower.toLowerCase();
        if (lower.indexOf("erro") >= 0 || lower.indexOf("falha") >= 0 || lower.indexOf("desconect") >= 0) {
            enterSafeMode("Interface reportou erro: " + msg);
        }
    }
}

// ----------------------------------------------------------
void setup() {
    pinMode(outputPin, OUTPUT);

    setup_wifi();
    client.setServer(mqtt_server, mqtt_port);
    client.setCallback(mqttCallback);

    myPID.SetMode(AUTOMATIC);
    myPID.SetSampleTime(500);
    myPID.SetOutputLimits(0, 255);

    lastMQTTActivity = millis();
}

// ----------------------------------------------------------
void loop() {
    if (!client.connected()) reconnect_mqtt();
    client.loop();

    // ---------------- LEITURA DO TERMOPAR ------------------
    Input = thermocouple.readCelsius();

    if (isnan(Input) || Input == 35.75 || Input < -10 || Input > 500) {
        enterSafeMode("Leitura inválida / termopar desconectado: " + String(Input));
        return;
    }

    // ---------------- TIMEOUT DE 60s -----------------------
    if (millis() - lastMQTTActivity > 60000) {
        enterSafeMode("Sem comunicação MQTT por 60s.");
        return;
    }

    // ---------------- SE NÃO ESTÁ EM SAFE MODE -------------
    if (!safeMode) {
        myPID.Compute();

        if (Output > 0) digitalWrite(outputPin, HIGH);
        else digitalWrite(outputPin, LOW);

        logMQTT("Temp=" + String(Input) + " PID=" + String(Output));

        // publica status
        String status = "{\"ligado\": true, \"funcionando\": " +
            String(Output > 0 ? "true" : "false") + "}";
        client.publish(mqtt_status_topic, status.c_str());
    }

    // ----------------- PUBLICAÇÃO MQTT ---------------------
    if (millis() - lastPublishTime >= publishInterval) {
        char json[80];
        snprintf(json, sizeof(json), "{\"temperatura\": %.2f}", Input);
        client.publish(mqtt_leitura_topic, json);
        lastPublishTime = millis();

        lastMQTTActivity = millis();
    }
}
