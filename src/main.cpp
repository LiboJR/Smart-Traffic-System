#include <WiFi.h>
#include <ThingSpeak.h>
#include <PubSubClient.h>
#include <WiFiClientSecure.h>
#include <time.h>

const char* ssid = "Wokwi-GUEST";
const char* password = "";

unsigned long channelID = 3336150;
const char* writeAPIKey = "QNBJSHFRPW8DFQFT";
WiFiClient tsClient;

/* ================= AZURE ================= */

const char* azureHost = "Smart-Traffic-iot.azure-devices.net";
const int azurePort = 8883;

const char* deviceId = "traffic-sensor-01";

const char* mqttUsername =
"Smart-Traffic-iot.azure-devices.net/traffic-sensor-01/?api-version=2018-06-30";

const char* mqttPassword =
"SharedAccessSignature sr=Smart-Traffic-iot.azure-devices.net%2Fdevices%2Ftraffic-sensor-01&sig=ccVJYSe7wsxGaBY9EKkEkF%2Fuq4T2W7Vz0Af8PBLHFf0%3D&se=1778842737";

const char* publishTopic =
"devices/traffic-sensor-01/messages/events/";

static const char* azureRootCA = R"EOF(
-----BEGIN CERTIFICATE-----
MIIDjjCCAnagAwIBAgIQAzrx5qcRqaC7KGSxHQn65TANBgkqhkiG9w0BAQsFADBh
MQswCQYDVQQGEwJVUzEVMBMGA1UEChMMRGlnaUNlcnQgSW5jMRkwFwYDVQQLExB3
d3cuZGlnaWNlcnQuY29tMSAwHgYDVQQDExdEaWdpQ2VydCBHbG9iYWwgUm9vdCBH
MjAeFw0xMzA4MDExMjAwMDBaFw0zODAxMTUxMjAwMDBaMGExCzAJBgNVBAYTAlVT
MRUwEwYDVQQKEwxEaWdpQ2VydCBJbmMxGTAXBgNVBAsTEHd3dy5kaWdpY2VydC5j
b20xIDAeBgNVBAMTF0RpZ2lDZXJ0IEdsb2JhbCBSb290IEcyMIIBIjANBgkqhkiG
9w0BAQEFAAOCAQ8AMIIBCgKCAQEAuzfNNNx7a8myaJCtSnX/RrohCgiN9RlUyfuI
2/Ou8jqJkTx65qsGGmvPrC3oXgkkRLpimn7Wo6h+4FR1IAWsULecYxpsMNzaHxmx
1x7e/dfgy5SDN67sH0NO3Xss0r0upS/kqbitOtSZpLYl6ZtrAGCSYP9PIUkY92eQ
q2EGnI/yuum06ZIya7XzV+hdG82MHauVBJVJ8zUtluNJbd134/tJS7SsVQepj5Wz
tCO7TG1F8PapspUwtP1MVYwnSlcUfIKdzXOS0xZKBgyMUNGPHgm+F6HmIcr9g+UQ
vIOlCsRnKPZzFBQ9RnbDhxSJITRNrw9FDKZJobq7nMWxM4MphQIDAQABo0IwQDAP
BgNVHRMBAf8EBTADAQH/MA4GA1UdDwEB/wQEAwIBhjAdBgNVHQ4EFgQUTiJUIBiV
5uNu5g/6+rkS7QYXjzkwDQYJKoZIhvcNAQELBQADggEBAGBnKJRvDkhj6zHd6mcY
1Yl9PMWLSn/pvtsrF9+wX3N3KjITOYFnQoQj8kVnNeyIv/iPsGEMNKSuIEyExtv4
NeF22d+mQrvHRAiGfzZ0JFrabA0UWTW98kndth/Jsw1HKj2ZL7tcu7XUIOGZX1NG
Fdtom/DzMNU+MeKNhJ7jitralj41E6Vf8PlwUHBHQRFXGU7Aj64GxJUTFy8bJZ91
8rGOmaFvE7FBcf6IKshPECBV1/MUReXgRPTqh5Uykw7+U0b6LJ3/iyK5S9kJRaTe
pLiaWN0bfVKfjllDiIGknibVb63dDcY3fe0Dkhvld1927jyNxF1WW6LZZm6zNTfl
MrY=
-----END CERTIFICATE-----
)EOF";

WiFiClientSecure azureClient;
PubSubClient mqttClient(azureClient);

/* ================= PINS ================= */

const int redA=13;
const int yellowA=12;
const int greenA=14;
const int trigA=33;
const int echoA=32;

const int redB=27;
const int yellowB=26;
const int greenB=25;
const int trigB=18;
const int echoB=19;

long duration;
int distanceA;
int distanceB;

/* ================= AI ================= */

#define HISTORY 5
int histA[HISTORY]={30,30,30,30,30};
int histB[HISTORY]={30,30,30,30,30};
int indexHist=0;

/* ================= WIFI ================= */

void connectWiFi()
{
  Serial.print("Connecting to WiFi");

  WiFi.begin(ssid,password);

  while(WiFi.status()!=WL_CONNECTED)
  {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.println("WiFi connected");
}

/* ================= TIME ================= */

void syncTime()
{
  configTime(3*3600,0,"pool.ntp.org");

  Serial.print("Syncing NTP time...");

  struct tm t;

  while(!getLocalTime(&t))
  {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.printf("Time synced: %02d:%02d:%02d\n",
  t.tm_hour,t.tm_min,t.tm_sec);
}

/* ================= AZURE ================= */

void connectAzure()
{
  if(mqttClient.connected()) return;

  Serial.print("Connecting to Azure IoT Hub");

  azureClient.setCACert(azureRootCA);

  mqttClient.setServer(azureHost,azurePort);
  mqttClient.setBufferSize(1024);

  Serial.print(" host=");
  Serial.print(azureHost);
  Serial.print(" port=");
  Serial.println(azurePort);

  int retries=0;

  while(!mqttClient.connected() && retries<5)
  {
    Serial.print(".");

    if(mqttClient.connect(deviceId,mqttUsername,mqttPassword))
    {
      Serial.println();
      Serial.println("Azure Connected!");
      return;
    }

    Serial.print(" rc=");
    Serial.println(mqttClient.state());

    delay(2000);
    retries++;
  }

  Serial.println();
  Serial.println("Azure connection failed");
}

/* ================= DISTANCE ================= */

int getDistance(int trig,int echo)
{
  digitalWrite(trig,LOW);
  delayMicroseconds(2);

  digitalWrite(trig,HIGH);
  delayMicroseconds(10);
  digitalWrite(trig,LOW);

  duration = pulseIn(echo, HIGH);

  int distance = duration * 0.034 / 2;
  return distance;
}

int trafficPercent(int distance)
{
  distance = constrain(distance, 5, 70);
  int percent = map(distance, 70, 5, 0, 100);
  return constrain(percent, 0, 100);
}

/* ================= AI TIME ================= */

int aiGreen(int dist,int* hist)
{
  float avg=0;

  for(int i=0;i<HISTORY;i++)
    avg+=hist[i];

  avg/=HISTORY;

  float congestion=1.0-constrain((dist-5)/55.0,0.0,1.0);

  int ms=4000+(8000*congestion);

  ms=constrain(ms,4000,12000);

  return ms;
}

/* ================= TRAFFIC LABEL ================= */

const char* trafficLabel(int trafficPercent)
{
  if(trafficPercent > 80) return "CRITICAL";
  if(trafficPercent > 60) return "HIGH";
  if(trafficPercent > 40) return "MEDIUM";
  return "LOW";
}

/* ================= AZURE SEND ================= */

void sendAzure(int dA,int dB,int tA,int tB)
{
  connectAzure();

  if(!mqttClient.connected()) return;

  char payload[256];

  sprintf(payload,
  "{"
  "\"roadA\":%d,"
  "\"roadB\":%d,"
  "\"greenA\":%d,"
  "\"greenB\":%d"
  "}",
  dA,dB,tA/1000,tB/1000);

  mqttClient.publish(publishTopic,payload);

  Serial.println("Azure Sent");
  Serial.println(payload);
}

/* ================= SETUP ================= */

void setup()
{
  Serial.begin(115200);

  pinMode(redA,OUTPUT);
  pinMode(yellowA,OUTPUT);
  pinMode(greenA,OUTPUT);

  pinMode(redB,OUTPUT);
  pinMode(yellowB,OUTPUT);
  pinMode(greenB,OUTPUT);

  pinMode(trigA,OUTPUT);
  pinMode(echoA,INPUT);

  pinMode(trigB,OUTPUT);
  pinMode(echoB,INPUT);

  digitalWrite(redA,HIGH);
  digitalWrite(redB,HIGH);

  connectWiFi();
  syncTime();

  ThingSpeak.begin(tsClient);

  connectAzure();
}

/* ================= LOOP ================= */

void loop()
{
  mqttClient.loop();

  distanceA = getDistance(trigA, echoA);
  distanceB = getDistance(trigB, echoB);

  int roadA = trafficPercent(distanceA);
  int roadB = trafficPercent(distanceB);

  Serial.print("Road A distance: ");
  Serial.print(distanceA);
  Serial.print(" cm | Road B distance: ");
  Serial.print(distanceB);
  Serial.println(" cm");

  int gA = map(distanceA, 5, 70, 10, 60);
  int gB = map(distanceB, 5, 70, 10, 60);

  gA = constrain(gA, 10, 60);
  gB = constrain(gB, 10, 60);

  if (abs(distanceA - distanceB) > 20)
  {
    if (distanceA > distanceB)
      gA += 5;
    else
      gB += 5;
  }

  gA = constrain(gA, 10, 60);
  gB = constrain(gB, 10, 60);

  int timeA = gA * 1000;
  int timeB = gB * 1000;

  Serial.printf("{\"roadA\":%d,\"roadB\":%d,\"greenA\":%d,\"greenB\":%d}\n", roadA, roadB, gA, gB);
  Serial.println("============================");
  Serial.printf("Road A: %d cm [%s] | Traffic A: %d%%\n", distanceA, trafficLabel(roadA), roadA);
  Serial.printf("Road B: %d cm [%s] | Traffic B: %d%%\n", distanceB, trafficLabel(roadB), roadB);
  Serial.printf("Green times → A: %d s | B: %d s\n", gA, gB);

  ThingSpeak.setField(1, roadA);
  ThingSpeak.setField(2, roadB);
  ThingSpeak.writeFields(channelID, writeAPIKey);

  sendAzure(roadA, roadB, timeA, timeB);

  digitalWrite(greenB,LOW);
  digitalWrite(yellowB,LOW);
  digitalWrite(redB,HIGH);

  digitalWrite(redA,LOW);
  digitalWrite(greenA,HIGH);

  delay(timeA);

  digitalWrite(greenA,LOW);
  digitalWrite(yellowA,HIGH);

  delay(2000);

  digitalWrite(yellowA,LOW);
  digitalWrite(redA,HIGH);

  digitalWrite(redB,LOW);
  digitalWrite(greenB,HIGH);

  delay(timeB);

  digitalWrite(greenB,LOW);
  digitalWrite(yellowB,HIGH);

  delay(2000);

  digitalWrite(yellowB,LOW);
  digitalWrite(redB,HIGH);

  delay(2000);
}
