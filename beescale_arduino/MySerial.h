#ifndef _MYSERIAL_H_
#define _MYSERIAL_H_

#include "Arduino.h"


#define endl "\n"

class MySerial {
private:
    HardwareSerial& serial;
public:
    MySerial(HardwareSerial& serial) : serial(serial)
    {}

    MySerial& operator<<(int i) {
        serial.print(i);
        return *this;
    }

    MySerial& operator<<(unsigned long ul) {
        serial.print(ul);
        return *this;
    }

    MySerial& operator<<(long l) {
        serial.print(l);
        return *this;
    }

    MySerial& operator<<(float i) {
        serial.print(i);
        return *this;
    }


    MySerial& operator<<(const char* s) {
        serial.print(s);
        return *this;
    }
};


#endif
