// team RBX 메시 릴레이 - 노드 A (체인의 시작점)
// 시리얼 모니터에 "bye"를 입력하면 A -> B -> C -> D 순서로 메시지가 전달되고,
// D가 최종적으로 기존 MQTT 브로커(192.168.0.56)에 결과를 publish한다.
//
// 체인 순서: A -> B -> C -> D (이 파일은 A 전용)
// 업로드 전 확인: MESH_PREFIX / MESH_PASSWORD는 B, C, D와 반드시 동일해야 한다.

#include "painlessMesh.h"

#define MESH_PREFIX   "RBX"
#define MESH_PASSWORD "qwer1234"
#define MESH_PORT     5555

const char MY_ROLE   = 'A';
const char NEXT_ROLE = 'B';

Scheduler userScheduler;
painlessMesh mesh;

// 알려진 역할 -> nodeId 매핑 (ANNOUNCE 브로드캐스트로 갱신됨)
const char ROLE_CHARS[4] = {'A', 'B', 'C', 'D'};
uint32_t roleIds[4] = {0, 0, 0, 0};

int roleIndex(char role) {
  for (int i = 0; i < 4; i++) if (ROLE_CHARS[i] == role) return i;
  return -1;
}

uint32_t getRoleId(char role) {
  int idx = roleIndex(role);
  return (idx < 0) ? 0 : roleIds[idx];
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

void receivedCallback(uint32_t from, String &msg) {
  if (msg.startsWith("AN:")) {
    int c1 = msg.indexOf(':', 3);
    if (c1 < 0) return;
    char role = msg.charAt(3);
    uint32_t id = msg.substring(c1 + 1).toInt();
    setRoleId(role, id);
    return;
  }
  // A는 체인의 시작점이라 RL(릴레이) 메시지를 받을 일은 없지만,
  // 디버깅을 위해 들어오면 그대로 로그만 남긴다.
  Serial.println("수신(예상 밖): from=" + String(from) + " msg=" + msg);
}

void newConnectionCallback(uint32_t nodeId) {
  Serial.println("메시 연결됨: nodeId=" + String(nodeId));
}

void changedConnectionCallback() {
  Serial.println("메시 토폴로지 변경 감지 (노드 추가/이탈)");
}

void checkSerial() {
  if (!Serial.available()) return;
  String line = Serial.readStringUntil('\n');
  line.trim();
  if (line.length() == 0) return;

  if (line == "bye") {
    uint32_t bId = getRoleId(NEXT_ROLE);
    if (bId == 0) {
      Serial.println("아직 " + String(NEXT_ROLE) + " 노드를 찾지 못했습니다. 잠시 후 다시 입력하세요.");
      return;
    }
    String path = String(MY_ROLE);
    String relayMsg = "RL:" + path + ":" + line;
    mesh.sendSingle(bId, relayMsg);
    Serial.println("전송함: \"" + line + "\" (A -> " + String(NEXT_ROLE) + ")");
  } else {
    Serial.println("알 수 없는 명령: \"" + line + "\" (현재는 \"bye\"만 지원)");
  }
}

void setup() {
  Serial.begin(115200);

  mesh.setDebugMsgTypes(ERROR | STARTUP);
  mesh.init(MESH_PREFIX, MESH_PASSWORD, &userScheduler, MESH_PORT);
  mesh.onReceive(&receivedCallback);
  mesh.onNewConnection(&newConnectionCallback);
  mesh.onChangedConnections(&changedConnectionCallback);

  userScheduler.addTask(taskAnnounce);
  taskAnnounce.enable();

  Serial.println("노드 A 준비 완료. 시리얼 모니터에 bye 를 입력하면 B로 전송합니다.");
}

void loop() {
  mesh.update();
  checkSerial();
}
