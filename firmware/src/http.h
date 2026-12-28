#pragma once
// One HTTP request at a time, either over Wi-Fi or through tools/usb_bridge.py on the USB serial line.
#include <HTTPClient.h>
#include <WiFi.h>

struct UsbCh : public Stream {
  volatile uint8_t seq = 99, next = 1; volatile bool heard = false; volatile int status = 0; volatile uint32_t len = 0, got = 0; volatile uint16_t n = 0, pos = 0; uint8_t *buf = nullptr; char id = '0';
  int take(uint8_t *b, size_t k);          // >0 bytes, 0 = nothing yet, -1 = end of body
  int available() override { return n - pos; }
  int read() override { uint8_t b; return take(&b, 1) > 0 ? b : -1; }
  int peek() override { return n > pos ? buf[pos] : -1; }
  size_t write(uint8_t) override { return 0; }
};
class Http {
  HTTPClient h; WiFiClient c; int ch;
public:
  explicit Http(int channel) : ch(channel) {}              // 0 polling, 1 commands, 2 emergency stop
  int open(const String &path, bool post = false, uint32_t tmo = 4000);   // HTTP status, <0 = no answer
  int read(uint8_t *b, size_t n);
  Stream &stream();
  String body();
  void end();
  void drop() { end(); if (!usb()) c.stop(); }
  static bool usb();
};
void usb_init();              // allocates the channels, call before the tasks start
bool usb_rx(uint8_t b);       // feeds one serial byte, true = it belonged to the bridge
