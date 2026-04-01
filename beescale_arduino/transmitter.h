#include "Arduino.h"
#include <Regexp.h>


int receive(char* buffer, int buffer_size, HardwareSerial& modem_serial, int delay_msec = 200) {
  int read_count = 0;

  delay(delay_msec);
  while (read_count < buffer_size && modem_serial.available()) {
    buffer[read_count] = char(modem_serial.read());
    read_count ++;
  }
  
  return read_count;
}

/**
 * @brief send_command
 * @param command
 * @param modem_serial
 * @param expect_expression
 * @param total_delay_msec
 *
 * @return 1 in case total_delay was exceeded without a match, 0 in case we got a positive matching
 */
int send_command(char* command, HardwareSerial& modem_serial, char* expect_expression="", float total_delay_msec=1000) {
  Serial.print("sending: ");
  Serial.println(command);
  Serial.print("expecting: ");
  Serial.println(expect_expression);

  char* expect_string = "OK";
  
  modem_serial.print(command);

  if (expect_expression == "") // nothing to do
    return 0;

#define BUFFER_SIZE 500
#define DEFAULT_DELAY 200
  char read_count = 0;
  char buffer[BUFFER_SIZE];


  int delayed_so_far = 0;
  int read_so_far = 0;

  while (delayed_so_far  < total_delay_msec) {

    read_so_far += receive(&buffer[read_so_far], BUFFER_SIZE-read_so_far-1, modem_serial, DEFAULT_DELAY); // -1 to accomodate for the end of the string character
    buffer[read_so_far] = 0; // mark the end of the string
    delayed_so_far += DEFAULT_DELAY;
    
    MatchState ms;
    ms.Target (buffer, read_so_far);
    char match_result = ms.Match(expect_expression);

    if (match_result == REGEXP_MATCHED) {
        mySerial << "matched expression '" << expect_expression << "'\n";
      Serial.println(expect_expression);
      return 0;
    } else
    if (match_result == REGEXP_NOMATCH) {
      Serial.print(".");
      continue;
    } else {
      Serial.println("MATCH ERROR. Breaking out of 'expect' loop");
      // break;
      return 1;
    }
  }

  // delayed_so_far >= total_delay_msec
  mySerial << "timeout expired with no match." << "Expected: " << "'" << expect_expression << "' but got '" << buffer << "'\n";
  return 1;
}


void ModemPowerOff() {
    Serial.println("Powering off SIM7000G...");
    int result = send_command("AT+CPOWD=1\r", Serial2, "NORMAL POWER DOWN", 5000);
    if (result != 0) {
        Serial.println("Graceful shutdown failed, using PWRKEY");
        digitalWrite(SIM7000G_POWER_PIN, LOW);
        delay(1200);
        digitalWrite(SIM7000G_POWER_PIN, HIGH);
    }
}

void ModemPowerOn() {
    Serial.println("Powering on SIM7000G...");
    digitalWrite(SIM7000G_POWER_PIN, LOW);
    delay(1000);
    digitalWrite(SIM7000G_POWER_PIN, HIGH);
    delay(3000);  // wait for modem to boot
    int result = send_command("AT\r", Serial2, "OK", 5000);
    if (result != 0)
        Serial.println("Warning: SIM7000G not responding after power on");
}

// eg. packet: {temperature:25}
void send_metrics(char* json_data) {

  int data_length = strlen(json_data);
#define BUFFER_SIZE 1000

  char buffer[BUFFER_SIZE];

  
  int result = send_command("AT\r", Serial2, "OK", 1000);
  if (result != 0) {
      Serial.println("Error. Can't talk to the modem. Plain 'AT' failed");
      return;
  }


  send_command("AT+COPS?\r", Serial2, "OK", 1000);
  send_command("AT+CFUN=1\r", Serial2, "OK", 1000);
  send_command("AT+CPIN?\r", Serial2, "OK", 1000);
  send_command("AT+CGREG?\r", Serial2, "OK", 1000);

  send_command("AT+CPSI?\r", Serial2, "OK", 1000);
  
  send_command("AT+CSTT=\"sensor.net\",\"\",\"\"\r", Serial2, "OK", 10000);
  send_command("AT+CIICR\r", Serial2, "OK", 8000);
  send_command("AT+CIFSR\r", Serial2, "%d%d?%d?%.%d%d?%d?%.%d%d?%d?%.%d%d?%d?", 4000);  // match IP address

  sprintf(buffer, "AT+CIPSTART=\"TCP\",\"%s\"," THINGSBOARD_PORT "\r", THINGSBOARD_HOST);
  send_command(buffer, Serial2, "CONNECT", 4000 + 4000);
  
  send_command("AT+cipsend\r", Serial2, ">", 2000);
  
  sleep(0.5);

  sprintf(buffer, "POST /api/v1/%s/telemetry HTTP/1.1\r\n", DEVICE_TOKEN);
  send_command(buffer, Serial2);
  sprintf(buffer, "Host: " THINGSBOARD_HOST "\r\n");
  send_command(buffer, Serial2);  
  sprintf(buffer, "Content-Type:application/json\r\n");
  send_command(buffer, Serial2);
  sprintf(buffer, "Content-Length: %d\r\n\r\n", data_length); // two cr/nl characters
  send_command(buffer, Serial2);
  sprintf(buffer, "%s\x1a", json_data);

  send_command(buffer, Serial2, "OK", 15000);

  
  send_command("AT+CIPCLOSE\r", Serial2, "OK", 1000);
  send_command("AT+CIPSHUT\r", Serial2, "OK", 1000);
}
