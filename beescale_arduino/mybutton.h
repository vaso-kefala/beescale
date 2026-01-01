#ifndef MYBUTTON_H
#define MYBUTTON_H


class QueueItem {
    bool blank = true;
    int ms;
public:

    QueueItem() {}
    bool isBlank() { return blank; }

    friend MySerial& operator<<(MySerial& ser, QueueItem qi);
};


struct DHTResult {
  float humi = 0.0f;
  float tempC = 0.0f;
};

struct HX711Result {
  float single = 0.0f;
};

namespace ISRContext {
    Queue<QueueItem> PinStatus;
}


MySerial& operator<<(MySerial& ser, QueueItem qi) {
    mySerial << "QueueItem(" << "ms:" << qi.ms << ")";
    return ser;
}

MySerial& operator<<(MySerial& ser, Queue<QueueItem> queue) {
        ser << "Queue<T>(";
        for (QueueItem& i : queue.data) {
            ser << i << ", ";
        }
        ser << endl;
        return ser;
}




#endif // MYBUTTON_H
