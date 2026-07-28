/*
  CARRITO - ESP32-C3 Super Mini + 4 servos SG90 (modificados a rotación continua)
  Control por WiFi: el ESP32 crea su propia red, te conectas con el cel y
  abres la IP que muestra la pantalla OLED en el navegador.

  PINES (ajusta según la serigrafía de tu board — evita GPIO2/8/9 y 18/19,
  son pines de boot/USB en el ESP32-C3):
    Servo delantero izq. -> GPIO0
    Servo delantero der. -> GPIO1
    Servo trasero izq.   -> GPIO3
    Servo trasero der.   -> GPIO4
    OLED SDA             -> GPIO5
    OLED SCL             -> GPIO6

  LIBRERÍAS (Arduino IDE > Herramientas > Administrar bibliotecas):
    - ESP32Servo       (Kevin Harrington)
    - Adafruit SSD1306
    - Adafruit GFX Library
    (WiFi.h y WebServer.h ya vienen con el core "esp32" de Espressif —
    instálalo desde el Board Manager si no lo tienes, y selecciona tu
    ESP32-C3 en Herramientas > Placa)

  ALIMENTACIÓN: revisa las notas completas en el chat. Resumen: NO cuelgues
  servos ni el ESP32-C3 directo de una batería de más de ~6V, y usa fuentes
  separadas para servos y para el ESP32-C3 (compartir una sola puede
  resetear el micro por la caída de voltaje).
*/

#include <WiFi.h>
#include <WebServer.h>
#include <ESP32Servo.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ---------- WIFI ----------
const char* AP_SSID = "Carrito-Anna";
const char* AP_PASS = "carrito123"; // minimo 8 caracteres

// ---------- PINES SERVOS ----------
const int PIN_SERVO_FL = 0;
const int PIN_SERVO_FR = 1;
const int PIN_SERVO_BL = 3;
const int PIN_SERVO_BR = 4;

// ---------- PINES OLED (I2C) ----------
const int PIN_SDA = 5;
const int PIN_SCL = 6;
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64 // si tu OLED es de 128x32, cambia esto a 32
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// ---------- CALIBRACION SERVOS ----------
// 1500us = parado (teorico). Si alguna llanta no queda quieta en STOP,
// ajusta este valor +-20us hasta que sí.
const int STOP_US = 1500;
const int SPEED_US = 400; // que tanto se aleja de STOP_US a velocidad maxima

// Si una llanta gira al reves de lo esperado, cambia su valor aqui
// (es normal necesitar ajustar esto la primera vez que pruebas)
const bool INVERT_FL = false;
const bool INVERT_FR = true;
const bool INVERT_BL = false;
const bool INVERT_BR = true;

Servo servoFL, servoFR, servoBL, servoBR;
WebServer server(80);

void setSpeed(Servo &servo, int speed, bool invert) {
  // speed: -100 (reversa) a 100 (adelante), 0 = parado
  if (invert) speed = -speed;
  int us = STOP_US + map(speed, -100, 100, -SPEED_US, SPEED_US);
  servo.writeMicroseconds(us);
}

void moveCarrito(int left, int right) {
  setSpeed(servoFL, left, INVERT_FL);
  setSpeed(servoBL, left, INVERT_BL);
  setSpeed(servoFR, right, INVERT_FR);
  setSpeed(servoBR, right, INVERT_BR);
}

void stopCarrito() {
  moveCarrito(0, 0);
}

// ---------- PAGINA WEB (autocontenida, sin internet ni CDN) ----------
const char PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html><head><meta name="viewport" content="width=device-width, initial-scale=1">
<style>
body{font-family:sans-serif;text-align:center;background:#111;color:#fff;margin:0;padding:20px}
button{width:80px;height:80px;font-size:28px;margin:6px;border-radius:14px;border:none;background:#333;color:#fff}
button:active{background:#555}
.row{display:flex;justify-content:center}
</style></head><body>
<h2>Carrito</h2>
<div class="row"><button ontouchstart="go('adelante')" ontouchend="go('alto')" onmousedown="go('adelante')" onmouseup="go('alto')">&#9650;</button></div>
<div class="row">
<button ontouchstart="go('izquierda')" ontouchend="go('alto')" onmousedown="go('izquierda')" onmouseup="go('alto')">&#9664;</button>
<button onclick="go('alto')">&#9632;</button>
<button ontouchstart="go('derecha')" ontouchend="go('alto')" onmousedown="go('derecha')" onmouseup="go('alto')">&#9654;</button>
</div>
<div class="row"><button ontouchstart="go('atras')" ontouchend="go('alto')" onmousedown="go('atras')" onmouseup="go('alto')">&#9660;</button></div>
<script>
function go(dir){ fetch('/mover?dir=' + dir); }
document.addEventListener('touchstart', function(e){ if(e.target.tagName==='BUTTON') e.preventDefault(); }, {passive:false});
</script>
</body></html>
)rawliteral";

void handleRoot() {
  server.send_P(200, "text/html", PAGE);
}

void handleMover() {
  String dir = server.arg("dir");
  if (dir == "adelante") moveCarrito(100, 100);
  else if (dir == "atras") moveCarrito(-100, -100);
  else if (dir == "izquierda") moveCarrito(-100, 100);
  else if (dir == "derecha") moveCarrito(100, -100);
  else moveCarrito(0, 0); // "alto"
  server.send(200, "text/plain", "OK");
}

void setup() {
  Serial.begin(115200);

  servoFL.setPeriodHertz(50);
  servoFR.setPeriodHertz(50);
  servoBL.setPeriodHertz(50);
  servoBR.setPeriodHertz(50);
  servoFL.attach(PIN_SERVO_FL, 1000, 2000);
  servoFR.attach(PIN_SERVO_FR, 1000, 2000);
  servoBL.attach(PIN_SERVO_BL, 1000, 2000);
  servoBR.attach(PIN_SERVO_BR, 1000, 2000);
  stopCarrito();

  Wire.begin(PIN_SDA, PIN_SCL);
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("No se detecto la OLED (checa direccion I2C, prueba 0x3D)");
  }
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);

  WiFi.softAP(AP_SSID, AP_PASS);
  IPAddress ip = WiFi.softAPIP();

  display.setCursor(0, 0);
  display.println("Carrito listo!");
  display.print("Red: "); display.println(AP_SSID);
  display.print("IP: "); display.println(ip.toString());
  display.display();

  server.on("/", handleRoot);
  server.on("/mover", handleMover);
  server.begin();

  Serial.println("Servidor listo, IP:");
  Serial.println(ip);
}

void loop() {
  server.handleClient();
}
