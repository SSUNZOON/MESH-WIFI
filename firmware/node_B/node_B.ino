// team RBX 메시 릴레이 - 노드 B (중간 릴레이)
// A에게서 받은 메시지를 C로 전달한다.
//
// 체인 순서: A -> B -> C -> D (이 파일은 B 전용)
// 업로드 전 확인: MESH_PREFIX / MESH_PASSWORD는 A, C, D와 반드시 동일해야 한다.

#include "painlessMesh.h"

#define MESH_PREFIX   "RBX"
#define MESH_PASSWORD "qwer1234"
#define MESH_PORT     5555

const char MY_ROLE   = 'B';
const char NEXT_ROLE = 'C';

Scheduler userScheduler;
painlessMesh mesh;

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

  if (msg.startsWith("RL:")) {
    int c1 = msg.indexOf(':', 3);
    if (c1 < 0) return;
    String path = msg.substring(3, c1);
    String payload = msg.substring(c1 + 1);
    Serial.println("릴레이 수신: 경로=" + path + " 내용=" + payload);

    String newPath = path + String(MY_ROLE);
    uint32_t nextId = getRoleId(NEXT_ROLE);
    if (nextId == 0) {
      Serial.println("다음 홉(" + String(NEXT_ROLE) + ")을 아직 모릅니다. 전달 실패.");
      return;
    }
    String relayMsg = "RL:" + newPath + ":" + payload;
    mesh.sendSingle(nextId, relayMsg);
    Serial.println("전달함: " + String(MY_ROLE) + " -> " + String(NEXT_ROLE));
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
  mesh.init(MESH_PREFIX, MESH_PASSWORD, &userScheduler, MESH_PORT);
  mesh.onReceive(&receivedCallback);
  mesh.onNewConnection(&newConnectionCallback);
  mesh.onChangedConnections(&changedConnectionCallback);

  userScheduler.addTask(taskAnnounce);
  taskAnnounce.enable();

  Serial.println("노드 B 준비 완료. A -> B -> C 릴레이 대기 중.");
}

void loop() {
  mesh.update();
}
