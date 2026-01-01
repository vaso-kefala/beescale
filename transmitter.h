#include "Arduino.h"


void send_command(char* command, HardwareSerial& modem_serial, float sleep_msec=1000) {
  Serial.print("sending: ");
  Serial.println(command);
  
  modem_serial.print(command);

#define BUFFER_SIZE 100
  char read_count = 0;
  char buffer[BUFFER_SIZE];

  while (read_count < (BUFFER_SIZE-1) && modem_serial.available()) {
    buffer[read_count] = char(modem_serial.read());
    read_count ++;
  }  

  delay(sleep_msec);
  while (read_count < (BUFFER_SIZE-1) && modem_serial.available()) {
    buffer[read_count] = char(modem_serial.read());
    read_count ++;
  } 

  buffer[read_count] = 0; // mark the end of the string

  Serial.print("received: ");
  Serial.println(buffer);
}

// eg. packet: {temperature:25}
void send_metrics(char* json_data, char* device_token, char* domain_or_ip) {

  int data_length = strlen(json_data);
#define BUFFER_SIZE 1000

  char buffer[BUFFER_SIZE];

  
  send_command("AT\r", Serial2);
  send_command("AT+COPS?\r", Serial2);
  send_command("AT+CFUN=1\r", Serial2);
  send_command("AT+CPIN?\r", Serial2);
  send_command("AT+CGREG?\r", Serial2);
  send_command("AT+CSTT=\"sensor.net\",\"\",\"\"\r", Serial2, 4000);
  send_command("AT+CIICR\r", Serial2);
  send_command("AT+CIFSR\r", Serial2, 4000);

  sprintf(buffer, "AT+CIPSTART=\"TCP\",\"%s\",80\r", domain_or_ip);
  send_command(buffer, Serial2, 4000 + 4000);
  
  send_command("AT+cipsend\r", Serial2, 2000);
  
  sleep(0.5);

  sprintf(buffer, "POST /api/v1/%s/telemetry HTTP/1.1\r\n", device_token);
  send_command(buffer, Serial2);
  sprintf(buffer, "Host: eu.thingsboard.cloud\r\n");
  send_command(buffer, Serial2);  
  sprintf(buffer, "Content-Type:application/json\r\n");
  send_command(buffer, Serial2);
  sprintf(buffer, "Content-Length: %d\r\n\r\n", data_length); // two cr/nl characters
  send_command(buffer, Serial2);
  sprintf(buffer, "%s\x1a", json_data);
  send_command(buffer, Serial2);  

  
  send_command("AT+CIPCLOSE\r", Serial2);
  send_command("AT+CIPSHUT\r", Serial2);
}
