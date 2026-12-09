#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <time.h>

// Red por defecto
const char* DEFAULT_SSID = "santiwifi-2.4G";
const char* DEFAULT_PASS = "014789262";

// Access Point de respaldo
const char* AP_SSID = "Balanza_AP";
const char* AP_PASS = "12345678";

WebServer server(80);
Preferences prefs;

// Mapeo exacto según arbol_menu.c
const char* NOMBRES_ALIMENTOS[] = {
    "Sin alimento", // 0
    "Lomo",         // 1
    "Pechuga",      // 2
    "Bondiola",     // 3
    "Espinaca",     // 4
    "Lentejas",     // 5
    "Papa"          // 6
};
const int CANT_ALIMENTOS = sizeof(NOMBRES_ALIMENTOS) / sizeof(NOMBRES_ALIMENTOS[0]);

// Últimos datos recibidos de la EDU-CIAA
int    datoId        = 0;
float  datoPeso      = 0.0f;
float  datoKcal      = 0.0f;
float  datoProt      = 0.0f;
float  datoCarb      = 0.0f;
float  datoGras      = 0.0f;
String datoFechaHora = "Esperando medicion...";
bool   modoAP        = false;
String bufferSerial  = "";

String obtenerFechaHora() {
    if (modoAP) return "Sin internet (Modo AP)";
    struct tm timeinfo;
    if (!getLocalTime(&timeinfo, 10)) {
        return "Sincronizando hora...";
    }
    char buf[25];
    strftime(buf, sizeof(buf), "%d/%m/%Y %H:%M:%S", &timeinfo);
    return String(buf);
}

void procesarLineaUART(String linea) {
    linea.trim();
    if (!linea.startsWith("ID:")) return;

    int id = 0;
    float w = 0, k = 0, p = 0, c = 0, g = 0;
    int leidos = sscanf(linea.c_str(), "ID:%d,W:%f,K:%f,P:%f,C:%f,G:%f",
                        &id, &w, &k, &p, &c, &g);

    if (leidos == 6) {
        datoId        = (id >= 0 && id < CANT_ALIMENTOS) ? id : 0;
        datoPeso      = w;
        datoKcal      = k;
        datoProt      = p;
        datoCarb      = c;
        datoGras      = g;
        datoFechaHora = obtenerFechaHora();
    }
}

void handleRoot() {
    String html = "<!DOCTYPE html><html lang='es'><head><meta charset='UTF-8'>";
    html += "<meta name='viewport' content='width=device-width,initial-scale=1'>";
    if (!modoAP) html += "<meta http-equiv='refresh' content='3'>";
    html += "<title>Balanza Nutricional</title>";
    html += "<style>body{font-family:sans-serif;max-width:420px;margin:20px auto;padding:15px;background:#f4f4f4}";
    html += ".card{background:#fff;padding:15px;border-radius:8px;box-shadow:0 2px 5px rgba(0,0,0,.1);margin-bottom:15px}";
    html += "h2{margin-top:0;color:#333}table{width:100%;border-collapse:collapse}td{padding:8px 0;border-bottom:1px solid #eee}";
    html += "input{width:100%;padding:8px;margin:5px 0 10px;box-sizing:border-box}button{width:100%;padding:10px;background:#007bff;color:#fff;border:0;border-radius:5px;cursor:pointer}</style>";
    html += "</head><body>";

    // Tarjeta de datos de la balanza
    html += "<div class='card'><h2>Balanza Nutricional</h2><table>";
    html += "<tr><td><b>Alimento:</b></td><td>" + String(NOMBRES_ALIMENTOS[datoId]) + "</td></tr>";
    html += "<tr><td><b>Peso:</b></td><td>" + String(datoPeso, 1) + " g</td></tr>";
    html += "<tr><td><b>Calorias:</b></td><td>" + String(datoKcal, 1) + " kcal</td></tr>";
    html += "<tr><td><b>Proteinas:</b></td><td>" + String(datoProt, 1) + " g</td></tr>";
    html += "<tr><td><b>Carbohidratos:</b></td><td>" + String(datoCarb, 1) + " g</td></tr>";
    html += "<tr><td><b>Grasas:</b></td><td>" + String(datoGras, 1) + " g</td></tr>";
    html += "<tr><td><b>Fecha y hora:</b></td><td>" + datoFechaHora + "</td></tr>";
    html += "</table></div>";

    // Formulario WiFi (visible siempre en modo AP, o accesible en /wifi)
    if (modoAP) {
        html += "<div class='card'><h3>Configurar nueva red WiFi</h3>";
        html += "<form action='/guardar_wifi' method='POST'>";
        html += "SSID:<input type='text' name='ssid' required>";
        html += "Password:<input type='password' name='pass'>";
        html += "<button type='submit'>Guardar y Reiniciar</button></form></div>";
    } else {
        html += "<p style='text-align:center'><a href='/wifi'>Cambiar red WiFi</a></p>";
    }

    html += "</body></html>";
    server.send(200, "text/html", html);
}

void handleWifiPage() {
    String html = "<!DOCTYPE html><html lang='es'><head><meta charset='UTF-8'><meta name='viewport' content='width=device-width,initial-scale=1'></head>";
    html += "<body style='font-family:sans-serif;max-width:360px;margin:30px auto'>";
    html += "<h3>Configurar WiFi</h3><form action='/guardar_wifi' method='POST'>";
    html += "SSID:<br><input type='text' name='ssid' style='width:100%;padding:8px;margin:5px 0' required><br>";
    html += "Password:<br><input type='password' name='pass' style='width:100%;padding:8px;margin:5px 0'><br><br>";
    html += "<button type='submit' style='width:100%;padding:10px'>Guardar y Reiniciar</button>";
    html += "</form><br><a href='/'>Volver</a></body></html>";
    server.send(200, "text/html", html);
}

void handleGuardarWifi() {
    String nuevoSsid = server.arg("ssid");
    String nuevoPass = server.arg("pass");

    prefs.begin("wifi", false);
    prefs.putString("ssid", nuevoSsid);
    prefs.putString("pass", nuevoPass);
    prefs.end();

    server.send(200, "text/html", "<h3>Red guardada. Reiniciando ESP32...</h3>");
    delay(1500);
    ESP.restart();
}

void conectarWiFi() {
    prefs.begin("wifi", true);
    String ssid = prefs.getString("ssid", DEFAULT_SSID);
    String pass = prefs.getString("pass", DEFAULT_PASS);
    prefs.end();

    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid.c_str(), pass.c_str());

    Serial.print("Conectando a ");
    Serial.println(ssid);

    int intentos = 0;
    while (WiFi.status() != WL_CONNECTED && intentos < 20) {
        delay(500);
        Serial.print(".");
        intentos++;
    }

    if (WiFi.status() == WL_CONNECTED) {
        modoAP = false;
        Serial.println("\nWiFi conectado! IP: " + WiFi.localIP().toString());
        // Hora Argentina (UTC-3)
        configTime(-3 * 3600, 0, "pool.ntp.org", "time.nist.gov");
    } else {
        modoAP = true;
        WiFi.mode(WIFI_AP);
        WiFi.softAP(AP_SSID, AP_PASS);
        Serial.println("\nNo se encontro la red. Modo AP activo!");
        Serial.println("Conectate a 'Balanza_AP' y entra a: http://" + WiFi.softAPIP().toString());
    }
}

void setup() {
    Serial.begin(115200);
    conectarWiFi();

    server.on("/", handleRoot);
    server.on("/wifi", handleWifiPage);
    server.on("/guardar_wifi", HTTP_POST, handleGuardarWifi);
    server.begin();
}

void loop() {
    server.handleClient();

    while (Serial.available()) {
        char c = (char)Serial.read();
        if (c == '\n') {
            procesarLineaUART(bufferSerial);
            bufferSerial = "";
        } else if (c != '\r') {
            bufferSerial += c;
        }
    }
}