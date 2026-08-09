# mesh_relay — RBX 팀 WiFi 메시 릴레이 (A → B → C → D)

XIAO ESP32C6 네 대를 painlessMesh로 묶어, A의 시리얼 모니터에 `bye`를 입력하면
A → B → C → D 순서로 메시지가 전달되고, D가 최종적으로 기존 MQTT 브로커
(`192.168.0.56:1883`)에 결과를 publish하는 예제입니다. 결과는 새 대시보드
`web/dashboard-mesh.html`에서 실시간으로 표시됩니다.

이 프로젝트는 `wifimesh.md`(painlessMesh 기본 예제)를 기반으로 하며, 기존
`team_RBX` MQTT 퀴즈 프로젝트/브로커와는 별개의 새 화면·토픽을 사용합니다.

## 역할 한눈에 보기

| 역할 | 담당 | 하는 일 | 준비물 |
|---|---|---|---|
| A | 본인(체인 시작점) | 시리얼 모니터에 `bye` 입력 → B로 전송 | XIAO ESP32C6 1대 |
| B | 팀원 | A → C 중계만 함 (설정 거의 없음) | XIAO ESP32C6 1대 |
| C | 팀원 | B → D 중계만 함 (설정 거의 없음) | XIAO ESP32C6 1대 |
| D | 팀원 | C에게서 최종 수신 + 기존 팀 Wi-Fi/브로커로 MQTT publish | XIAO ESP32C6 1대, 팀 Wi-Fi 정보 |

B, C는 이 저장소를 그대로 받아 자기 보드에 업로드만 하면 되고, D만 추가로
`arduino_secrets.h`에 팀 Wi-Fi 정보를 입력해야 합니다. 아래 순서대로 진행하세요.

## 0. 공통 준비물 (A, B, C, D 모두)

1. [Arduino CLI 설치](https://arduino.github.io/arduino-cli/latest/installation/) 후 확인:
   ```powershell
   arduino-cli version
   ```
2. ESP32 코어 설치:
   ```powershell
   arduino-cli core update-index --additional-urls "https://espressif.github.io/arduino-esp32/package_esp32_index.json"
   arduino-cli core install esp32:esp32 --additional-urls "https://espressif.github.io/arduino-esp32/package_esp32_index.json"
   ```
3. 필요한 라이브러리 설치:
   ```powershell
   arduino-cli lib install "Painless Mesh" "TaskScheduler" "ArduinoJson" "Async TCP" "PubSubClient"
   ```
   - `Painless Mesh`는 `TaskScheduler`, `ArduinoJson`에 의존하고, ESP32에서 비동기 TCP를
     맡는 `Async TCP`(ESP32Async 포크, 3.x)도 함께 필요합니다.
   - 설치 확인: `arduino-cli lib list` 에 다섯 라이브러리가 모두 보이면 됩니다.
4. 이 저장소를 클론(또는 ZIP 다운로드) 받습니다.
   ```powershell
   git clone https://github.com/<owner>/MESH-WIFI.git
   cd MESH-WIFI\mesh_relay
   ```

## 값 (모든 노드 공통)

```cpp
#define MESH_PREFIX   "RBX"
#define MESH_PASSWORD "qwer1234"
#define MESH_PORT     5555
```

네 보드 모두 반드시 동일해야 같은 메시에 합류합니다. **같은 공간에 다른 조가 있다면
그 조는 다른 MESH_PREFIX/PASSWORD를 써야 서로 섞이지 않습니다.**

## 폴더 구성

```text
mesh_relay/
├─ README.md
├─ firmware/
│  ├─ node_A/node_A.ino   # 시리얼 "bye" 입력 → B로 전송 (체인 시작)
│  ├─ node_B/node_B.ino   # A → C 중계
│  ├─ node_C/node_C.ino   # B → D 중계
│  └─ node_D/
│     ├─ node_D.ino               # C에게서 최종 수신 + MQTT 브리지
│     ├─ arduino_secrets.example.h
│     └─ arduino_secrets.h        # 로컬 생성, Git 제외
└─ web/
   ├─ dashboard-mesh.html   # 실시간 릴레이 로그 화면
   ├─ mqtt.min.js
   └─ MQTT_LICENSE.md
```

## 역할별 접속 방법

### A (본인) — 시작 노드

추가 설정 없이 바로 컴파일·업로드하면 됩니다. `node_A.ino`에는 이미
`MESH_PREFIX`/`MESH_PASSWORD`가 들어 있습니다.

```powershell
arduino-cli board list
arduino-cli compile --fqbn esp32:esp32:XIAO_ESP32C6 .\firmware\node_A
arduino-cli upload  --port COM5 --fqbn esp32:esp32:XIAO_ESP32C6 .\firmware\node_A
```

`COM5`는 `arduino-cli board list`로 확인한 실제 포트로 바꿉니다. 업로드 후 115200
baud로 시리얼 모니터를 열면 `노드 A 준비 완료` 로그가 보입니다.

```powershell
arduino-cli monitor -p COM5 --config 115200
```

여기에 `bye`를 입력하고 Enter를 누르면 체인이 시작됩니다.

### B, C (팀원) — 중계 노드

설정값을 바꿀 필요가 전혀 없습니다. 자기 역할 폴더만 그대로 컴파일·업로드하면 됩니다.

```powershell
arduino-cli compile --fqbn esp32:esp32:XIAO_ESP32C6 .\firmware\node_B
arduino-cli upload  --port COM5 --fqbn esp32:esp32:XIAO_ESP32C6 .\firmware\node_B
```

C도 `node_B`를 `node_C`로만 바꿔서 동일하게 진행합니다. 업로드 후 시리얼 모니터에서
`노드 B(또는 C) 준비 완료`가 보이면 정상입니다. 이후에는 입력할 것 없이 A → D로
가는 메시지를 자동으로 중계합니다.

### D (팀원) — 종착 노드 + MQTT 브리지

```powershell
Copy-Item .\firmware\node_D\arduino_secrets.example.h .\firmware\node_D\arduino_secrets.h
```

그 다음 `arduino_secrets.h`를 열어 값을 채웁니다.

```cpp
#define STATION_SSID     "팀 공유 Wi-Fi 이름"
#define STATION_PASSWORD "팀 공유 Wi-Fi 비밀번호"
#define MQTT_HOST  "192.168.0.56"
#define MQTT_PORT  1883
#define MQTT_TOPIC "mesh/RBX/event"
```

`STATION_SSID`/`STATION_PASSWORD`는 D가 메시와 별개로 접속할 기존 공유 Wi-Fi이며,
`MQTT_HOST`는 그 네트워크에서 브로커가 이미 떠 있는 노트북의 IP입니다
(`team_RBX` 퀴즈와 같은 브로커를 재사용). **이 두 값은 팀 채팅 등 비공개 채널로만
전달받으세요. 이 저장소는 Public이므로 실제 Wi-Fi 이름·비밀번호를 README나 커밋에
직접 적지 마세요.**

값을 채웠으면 컴파일·업로드합니다.

```powershell
arduino-cli compile --fqbn esp32:esp32:XIAO_ESP32C6 .\firmware\node_D
arduino-cli upload  --port COM5 --fqbn esp32:esp32:XIAO_ESP32C6 .\firmware\node_D
```

## 동작 확인

1. A, B, C, D 순서 상관없이 모두 전원을 켭니다. (D는 켜지면 STATION_SSID에도 붙습니다)
2. 각 보드의 시리얼 모니터(115200 baud)에서 `노드 X 준비 완료` 로그와, 3초 간격 서로의
   ANNOUNCE를 수신했는지 확인합니다.
3. A의 시리얼 모니터에 `bye`를 입력하고 Enter.
4. A → B → C → D 순서로 각 보드 시리얼에 `릴레이 수신...` / `전달함...` 로그가 뜹니다.
5. D 시리얼에 `MQTT publish: {...}` 로그가 뜨면 성공입니다.
6. 브로커 노트북에서 대시보드를 엽니다.

```powershell
python -m http.server 8080 -d .\web
```

```text
http://192.168.0.56:8080/dashboard-mesh.html
```

A→B→C→D 노드가 순서대로 강조되고, 이벤트 로그에 `ABCD · bye`가 기록되면 정상입니다.

## MQTT 토픽

| 토픽 | 발행 주체 | 페이로드 |
|---|---|---|
| `mesh/RBX/event` | D | `{"path":"ABCD","message":"bye","ts":<millis>}` |

`team_RBX` 퀴즈가 쓰는 `classroom/#` 네임스페이스와 겹치지 않으므로 같은 브로커를
그대로 재사용해도 충돌하지 않습니다.

## 메시 통신 규약 (노드 간, 시리얼에는 안 보임)

- `AN:<role>:<nodeId>` — 각 노드가 3초마다 브로드캐스트하는 자기 소개. 이걸로 서로의
  현재 `nodeId`를 알아내 다음 홉을 찾습니다.
- `RL:<path>:<payload>` — 릴레이 메시지. `path`는 지금까지 거쳐온 노드(`"A"`, `"AB"`, ...),
  `payload`는 원본 메시지(`"bye"`).

## 알려진 제약과 주의사항

- **채널 문제**: ESP32는 AP+STA를 동시에 쓸 때 같은 Wi-Fi 채널만 쓸 수 있습니다. D가
  `STATION_SSID`(팀 공유 Wi-Fi)에 붙으면 메시 전체가 그 채널로 재조정되며, 이 몇 초 동안
  A/B/C의 릴레이가 잠시 끊길 수 있습니다. 자연스러운 현상이니 몇 초 뒤 재시도하세요.
- A가 `bye`를 입력했을 때 아직 B의 nodeId를 모르면("아직 B 노드를 찾지 못했습니다")
  ANNOUNCE가 한 번 더 돌 때까지(최대 3초) 기다렸다가 다시 입력하세요.
- 두 조가 같은 `MESH_PREFIX`/`MESH_PASSWORD`를 쓰면 서로 다른 조의 보드가 같은
  메시에 합류해 릴레이가 엉킬 수 있습니다.

## 다음 단계 — 토폴로지 재연결 전략 (예정)

지금 구현은 A→B→C→D가 고정된 순서로, 중간 노드가 완전히 꺼지면 그 지점에서
릴레이가 멈춥니다(예: B가 꺼지면 A→B 전송은 실패하고 C/D는 이후 메시지를 못 받음).
painlessMesh 자체는 노드 간 실제 무선 경로를 자동으로 재구성하는 self-healing
기능이 있으므로, 다음 확장은 이 지점을 다듬는 방향을 권장합니다.

- `roleIds` 맵을 "다음 고정 홉" 대신 "현재 살아있는 다음 후보들의 우선순위 목록"으로
  바꾸고, `changedConnectionCallback()`에서 오프라인이 감지된 노드를 후보에서 제외
- `mesh.sendSingle(nextId, ...)`이 실패하면(반환값 `false`) 그다음 후보로 재시도
- 각 노드가 주기적으로 자신이 마지막으로 성공한 다음 홉을 재브로드캐스트해 다른
  노드들도 현재 토폴로지를 공유하게 하기

## 보안 주의

`arduino_secrets.h`는 Wi-Fi 비밀번호를 담고 있으므로 절대 Git에 커밋하거나
출력·공유하지 마세요(`.gitignore`에 이미 포함).
