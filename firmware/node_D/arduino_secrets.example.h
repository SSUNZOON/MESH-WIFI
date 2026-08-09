#pragma once

// 이 파일을 arduino_secrets.h로 복사한 뒤 실제 환경 값을 입력하세요.
// 완성된 arduino_secrets.h는 절대 Git에 커밋하지 마세요.

// D가 메시와 별개로 접속할 기존 공유 Wi-Fi (예: 팀 MQTT 브로커가 떠 있는 네트워크)
#define STATION_SSID     "YOUR_WIFI_SSID"
#define STATION_PASSWORD "YOUR_WIFI_PASSWORD"

// 결과를 publish할 MQTT 브로커
#define MQTT_HOST  "192.168.0.56"
#define MQTT_PORT  1883
#define MQTT_TOPIC "mesh/RBX/event"
