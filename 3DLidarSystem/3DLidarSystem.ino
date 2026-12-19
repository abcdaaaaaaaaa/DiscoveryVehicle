#include <WiFi.h>
#include <Wire.h>
#include <TFLI2C.h>
#include <ESP32Servo.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>

int in1 = 23;
int in2 = 19;
int in3 = 18;
int in4 = 5;

int servoPin = 32;
int servoX = 180;

int steps[8][4] = {
  {1,0,0,0},
  {1,1,0,0},
  {0,1,0,0},
  {0,1,1,0},
  {0,0,1,0},
  {0,0,1,1},
  {0,0,0,1},
  {1,0,0,1}
};

int stepIndex = 0;

Servo scanServo;
TFLI2C tflI2C;

int Angle[24];
int Green[24];
int Temp = 0;

uint8_t tfAddr = TFL_DEF_ADR;

int16_t tfDist = 0;
int16_t tfFlux = 0;
int16_t tfTemp = 0;

static const char* verticalKey = "YSXKFJYHCZGW00DT";
static const char* horizontalKey = "DKH2JAX5CLOA7D83";

const char* ssid = "REPLACE_WITH_YOUR_SSID";
const char* password = "REPLACE_WITH_YOUR_PASSWORD";
const char* serverName = "https://lidar.iotdatas.net/datareceiver.php";

void setup() {
  Serial.begin(115200);

  pinMode(in1, OUTPUT);
  pinMode(in2, OUTPUT);
  pinMode(in3, OUTPUT);
  pinMode(in4, OUTPUT);

  scanServo.attach(servoPin);
  scanServo.write(servoX);

  Wire.begin();

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("");
  Serial.println(WiFi.localIP());
}

void loop() {

  int measured = 0;

  for (int section = 0; section < 24; section++) {

    for (int i = 0; i < 171; i++) {
      stepMotor(stepIndex);
      stepIndex = (stepIndex + 1) % 8;
      delayMicroseconds(1500);
    }

    if (readSection(section)) measured++;
  }

  for (int i = 0; i < 4104; i++) {
    stepIndex = (stepIndex - 1 + 8) % 8;
    stepMotor(stepIndex);
    delayMicroseconds(800);
  }

  if (measured > 0) sendData();
  else Serial.println("No lidar reading");

  servoX = (servoX == 180) ? 90 : 180;
  scanServo.write(servoX);
  delay(500);
}

bool readSection(int section) {

  for (int attempt = 0; attempt < 5; attempt++) {

    if (tflI2C.getData(tfDist, tfFlux, tfTemp, tfAddr)) {
      Angle[section] = int(tfDist) + 1000;
      Green[section] = int(uint16_t(tfFlux)) + 10000;
      Temp = tfTemp / 100 + 20;
      return true;
    }

    delay(10);
  }

  Angle[section] = 0;
  Green[section] = 0;
  return false;
}

void sendData() {

  const char* key = (servoX == 180) ? verticalKey : horizontalKey;

  char part[32];
  String httpRequestData = "api_key=" + String(key);

  for (int i = 0; i < 22; i++) {
    snprintf(part, sizeof(part), "%05d%04d", Green[i], Angle[i]);
    httpRequestData += "&field" + String(i + 1) + "=" + String(part);
  }

  snprintf(part, sizeof(part), "%05d%05d", Green[22], Green[23]);
  httpRequestData += "&field23=" + String(part);

  snprintf(part, sizeof(part), "%04d%04d%02d", Angle[22], Angle[23], Temp);
  httpRequestData += "&field24=" + String(part);

  postData(httpRequestData);
}

void postData(String httpRequestData) {
  NetworkClientSecure *client = new NetworkClientSecure;

  if (client) {
    client->setInsecure();

    {
      HTTPClient http;
      if (http.begin(*client, serverName)) {
        http.addHeader("Content-Type", "application/x-www-form-urlencoded");
        int code = http.POST(httpRequestData);
        Serial.println(code);
        http.end();
      }
    }

    delete client;
  }
}

void stepMotor(int s) {
  digitalWrite(in1, steps[s][0]);
  digitalWrite(in2, steps[s][1]);
  digitalWrite(in3, steps[s][2]);
  digitalWrite(in4, steps[s][3]);
}
