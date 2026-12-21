// ESP32-S3 passive wire tracer. No GPIO is driven as an output.
// Disconnect the seven LCD signal sockets at the green board with USB off.
// Probe the loose sockets with a female-to-male lead from GPIO16.
// Keep the probe away from 5V/VIN. Do not probe the ribbon connector.
#include <Arduino.h>

constexpr int probePin = 16;
constexpr int pins[] = {11,4,5,6,7,8,10};
constexpr const char *labels[] = {
  "upper 7 RESET", "lower 8 CS", "upper 9 CLK", "upper 8 D0",
  "lower 9 D1", "upper 10 D2", "lower 10 D3"
};
constexpr int count = sizeof(pins)/sizeof(pins[0]);
static_assert(sizeof(labels)/sizeof(labels[0])==count);

// Bias only one test line at a time. Precharge the probe in the opposite
// direction before each sample so a floating socket cannot retain a match.
bool follows(int pin, bool high) {
  pinMode(probePin, high ? INPUT_PULLDOWN : INPUT_PULLUP);
  delayMicroseconds(250);
  pinMode(probePin, INPUT);
  pinMode(pin, high ? INPUT_PULLUP : INPUT_PULLDOWN);
  delayMicroseconds(350);
  bool match = digitalRead(probePin)==high && digitalRead(pin)==high;
  pinMode(pin,INPUT);
  return match;
}

int scanLines() {
  int mask=0;
  for(int i=0;i<count;++i) {
    if(follows(pins[i],true) && follows(pins[i],false)
        && follows(pins[i],true) && follows(pins[i],false)) mask|=1<<i;
  }
  return mask;
}

void setup() {
  Serial.begin(115200);
  for(int pin:pins) pinMode(pin,INPUT);
  pinMode(probePin,INPUT);
  delay(800);
  Serial.println("WireCheck | GPIO16 probe | loose signal sockets only");
}
void loop() {
  static int last=-1, seen=0, reported=-1;
  static uint32_t stamp=0;
  int mask=scanLines();
  if(mask!=last) { last=mask; seen=0; }
  if(seen<3) ++seen;
  if(seen==3 && (mask!=reported || millis()-stamp>2000)) {
    reported=mask; stamp=millis();
    if(!mask) Serial.println("Open / no signal identified");
    if(mask & (mask-1)) Serial.println("Multiple signals detected - check for a bridge");
    for(int i=0;i<count;++i) if(mask & (1<<i))
      Serial.printf("GPIO %d -> expected at %s\n",pins[i],labels[i]);
  }
  delay(35);
}
