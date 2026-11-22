#include "Arduino.h"
#include <Regexp.h>

#define RX_BUFFER_SIZE 512
#define POLL_DELAY_MSEC 100

// Drop anything the modem sent earlier (late replies, URCs) so it can't
// satisfy the next expectation by accident.
void flush_input(HardwareSerial& modem_serial) {
  while (modem_serial.available())
    Serial.print(char(modem_serial.read()));
}

/**
 * @brief Send a command (may be empty) and wait until the modem's reply matches
 *        a Lua-style pattern (see the Regexp library).
 *
 * Fails early if the modem answers ERROR (and the pattern did not match).
 * Pass an empty expect_expression to send without waiting.
 *
 * @return 0 on match, 1 on timeout/ERROR/pattern error
 */
int send_command(const char* command, HardwareSerial& modem_serial,
                 const char* expect_expression = "", unsigned long total_delay_msec = 1000) {
  flush_input(modem_serial);

  if (command[0] != '\0') {
    Serial.print("sending: ");
    Serial.println(command);
    modem_serial.print(command);
  }

  if (expect_expression[0] == '\0')  // nothing to wait for
    return 0;

  Serial.print("expecting: ");
  Serial.println(expect_expression);

  char buffer[RX_BUFFER_SIZE];
  int read_so_far = 0;
  buffer[0] = 0;
  unsigned long start = millis();

  while (millis() - start < total_delay_msec) {
    delay(POLL_DELAY_MSEC);
    bool got_data = false;
    while (modem_serial.available()) {
      if (read_so_far >= RX_BUFFER_SIZE - 1) {
        // keep the newest half of the buffer
        int keep = RX_BUFFER_SIZE / 2;
        memmove(buffer, buffer + read_so_far - keep, keep);
        read_so_far = keep;
      }
      buffer[read_so_far++] = char(modem_serial.read());
      got_data = true;
    }
    buffer[read_so_far] = 0;
    if (!got_data)
      continue;

    MatchState ms;
    ms.Target(buffer, read_so_far);
    char match_result = ms.Match(expect_expression);

    if (match_result == REGEXP_MATCHED) {
      mySerial << "matched '" << expect_expression << "'\n";
      return 0;
    }
    if (match_result != REGEXP_NOMATCH) {
      mySerial << "pattern error in '" << expect_expression << "'\n";
      return 1;
    }
    if (strstr(buffer, "ERROR") != NULL || strstr(buffer, "CONNECT FAIL") != NULL) {
      mySerial << "modem error. Expected '" << expect_expression << "' but got '" << buffer << "'\n";
      return 1;
    }
  }

  mySerial << "timeout. Expected '" << expect_expression << "' but got '" << buffer << "'\n";
  return 1;
}

// Open GPRS + TCP, POST json_data to ThingsBoard, wait for the HTTP reply, tear down.
// eg. json_data: {"temperature":25}
// returns true if ThingsBoard answered HTTP 200
bool send_metrics(const char* json_data) {
  char buffer[600];
  bool ok = false;

  if (send_command("AT\r", Serial2, "OK", 2000) != 0) {
    Serial.println("Error. Can't talk to the modem. Plain 'AT' failed");
    return false;
  }

  // reset any IP session left over from an interrupted earlier attempt
  send_command("AT+CIPSHUT\r", Serial2, "SHUT OK", 10000);

  if (send_command("AT+CPIN?\r", Serial2, "READY", 5000) != 0) {
    Serial.println("Error. SIM not ready");
    return false;
  }
  send_command("AT+CFUN=1\r", Serial2, "OK", 10000);
  // registered: 1 = home, 5 = roaming ('+' must be escaped in Lua patterns)
  if (send_command("AT+CGREG?\r", Serial2, "%+CGREG: %d,[15]", 5000) != 0) {
    Serial.println("Error. Not registered on the network");
    return false;
  }
  send_command("AT+CPSI?\r", Serial2, "OK", 2000);  // informational

  do {
    if (send_command("AT+CSTT=\"sensor.net\",\"\",\"\"\r", Serial2, "OK", 10000) != 0) break;
    if (send_command("AT+CIICR\r", Serial2, "OK", 60000) != 0) break;
    if (send_command("AT+CIFSR\r", Serial2, "%d+%.%d+%.%d+%.%d+", 5000) != 0) break;  // IP address

    snprintf(buffer, sizeof(buffer), "AT+CIPSTART=\"TCP\",\"%s\",%s\r", THINGSBOARD_HOST, THINGSBOARD_PORT);
    if (send_command(buffer, Serial2, "CONNECT OK", 30000) != 0) break;

    if (send_command("AT+CIPSEND\r", Serial2, ">", 5000) != 0) break;

    // whole request in one go, terminated by Ctrl-Z
    snprintf(buffer, sizeof(buffer),
             "POST /api/v1/%s/telemetry HTTP/1.1\r\n"
             "Host: %s\r\n"
             "Content-Type: application/json\r\n"
             "Content-Length: %d\r\n"
             "Connection: close\r\n"
             "\r\n"
             "%s\x1a",
             DEVICE_TOKEN, THINGSBOARD_HOST, (int)strlen(json_data), json_data);
    if (send_command(buffer, Serial2, "SEND OK", 15000) != 0) break;

    // wait for ThingsBoard's answer
    if (send_command("", Serial2, "HTTP/1%.%d 200", 20000) != 0) {
      Serial.println("Error. No HTTP 200 from ThingsBoard");
      break;
    }
    ok = true;
    send_command("", Serial2, "CLOSED", 5000);  // server closes (Connection: close)
  } while (false);

  send_command("AT+CIPCLOSE\r", Serial2, "OK", 2000);  // ERROR is fine if already closed
  send_command("AT+CIPSHUT\r", Serial2, "SHUT OK", 10000);

  Serial.println(ok ? "telemetry sent OK" : "telemetry FAILED");
  return ok;
}
