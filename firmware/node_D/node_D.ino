// team RBX 메시 릴레이 - 노드 D (체인의 끝 + MQTT 브리지)
// C에게서 받은 메시지를 최종 수신하고, painlessMesh의 root/브리지 기능으로
// 기존 Wi-Fi(예: 팀 공유 Wi-Fi)에도 동시에 접속해 MQTT 브로커로 결과를 publish한다.
//
// 체인 순서: A -> B -> C -> D (이 파일은 D 전용, 종착점)
// 업로드 전 확인:
//  - MESH_PREFIX / MESH_PASSWORD는 A, B, C와 반드시 동일해야 한다.
//  - arduino_secrets.example.h를 arduino_secrets.h로 복사해
//    STATION_SSID / STATION_PASSWORD / MQTT_HOST를 입력한다.
//
// 주의(중요): painlessMesh는 ESP32의 Wi-Fi 라디오를 AP+STA로 동시에 쓰는데,
// AP와 STA는 같은 채널에서만 동작할 수 있다. D가 STATION_SSID(팀 공유 Wi-Fi)에 붙으면
// 메시 전체가 그 채널로 맞춰지도록 자동 재구성되므로, 연결 직후 몇 초간은
// 다른 노드들이 재연결하는 동안 릴레이가 잠시 끊길 수 있다. (자연스러운 현상이며
// 추후 토폴로지 재연결 전략을 다룰 때 이 부분을 함께 다듬으면 된다.)

#include "painlessMesh.h"
#include <WiFiClient.h>
#include <PubSubClient.h>
#include "arduino_secrets.h"

#define MESH_PREFIX   "RBX"
#define MESH_PASSWORD "qwer1234"
#define MESH_PORT     5555

const char MY_ROLE = 'D';

Scheduler userScheduler;
painlessMesh mesh;

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

const char ROLE_CHARS[4] = {'A', 'B', 'C', 'D'};
uint32_t roleIds[4] = {0, 0, 0, 0};

int roleIndex(char role) {
  for (int i = 0; i < 4; i++) if (ROLE_CHARS[i] == role) return i;
  return -1;
}

void setRoleId(char role, uint32_t id) {
  int idx = roleIndex(role);
  if (idx >= 0) roleIds[idx] = id;
}

void sendAnnounce() {
  String msg = "AN:" + String(MY_ROLE) + ":" + String(mesh.getNodeId());
  mesh.sendBroadcast(msg);
}

Task taskAnnounce(TASK_SECOND * 3, TASK_FOREVER, &sendAnnounce);

void ensureMqtt() {
  if (WiFi.status() != WL_CONNECTED) return;  // 아직 STATION_SSID에 연결 전이면 대기
  if (mqtt.connected()) return;

  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  String clientId = "meshD-" + String((uint32_t)ESP.getEfuseMac(), HEX);
  Serial.print("MQTT 브로커 " MQTT_HOST "에 연결 중... ");
  if (mqtt.connect(clientId.c_str())) {
    Serial.println("연결됨");
  } else {
    Serial.printf("실패, rc=%d\n", mqtt.state());
  }
}

void publishEvent(const String &path, const String &payload) {
  ensureMqtt();
  if (!mqtt.connected()) {
    Serial.println("MQTT 미연결 상태라 publish 실패: " + path + " / " + payload);
    return;
  }
  String json = "{\"path\":\"" + path + "\",\"message\":\"" + payload + "\",\"ts\":" + String(millis()) + "}";
  mqtt.publish(MQTT_TOPIC, json.c_str());
  Serial.println("MQTT publish: " + json);
}

void receivedCallback(uint32_t from, String &msg) {
  if (msg.startsWith("AN:")) {
    int c1 = msg.indexOf(':', 3);
    if (c1 < 0) return;
    char role = msg.charAt(3);
    uint32_t id = msg.substring(c1 + 1).toInt();
    setRoleId(role, id);
    return;
  }

  if (msg.startsWith("RL:")) {
    int c1 = msg.indexOf(':', 3);
    if (c1 < 0) return;
    String path = msg.substring(3, c1);
    String payload = msg.substring(c1 + 1);
    String finalPath = path + String(MY_ROLE);
    Serial.println("최종 수신: 경로=" + finalPath + " 내용=" + payload);
    publishEvent(finalPath, payload);
    return;
  }
}

void newConnectionCallback(uint32_t nodeId) {
  Serial.println("메시 연결됨: nodeId=" + String(nodeId));
}

void changedConnectionCallback() {
  Serial.println("메시 토폴로지 변경 감지 (노드 추가/이탈)");
}

void setup() {
  Serial.begin(115200);

  mesh.setDebugMsgTypes(ERROR | STARTUP);
  mesh.init(MESH_PREFIX, MESH_PASSWORD, &userScheduler, MESH_PORT, WIFI_AP_STA);
  mesh.stationManual(STATION_SSID, STATION_PASSWORD);
  mesh.setHostname("meshD");
  mesh.setRoot(true);
  mesh.setContainsRoot(true);

  mesh.onReceive(&receivedCallback);
  mesh.onNewConnection(&newConnectionCallback);
  mesh.onChangedConnections(&changedConnectionCallback);

  userScheduler.addTask(taskAnnounce);
  taskAnnounce.enable();

  Serial.println("노드 D 준비 완료. C -> D 수신 대기 + MQTT 브리지 시도 중.");
}

void loop() {
  mesh.update();
  if (WiFi.status() == WL_CONNECTED) {
    mqtt.loop();
  }
}
