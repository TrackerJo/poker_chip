// ESP32-S3, TOH143XRT-01CG2. Command-only test. No pixel transfers.
// CO5300 pp. 28, 131, 135: reads use bidirectional SIO0, not D1.
#include <Arduino.h>
#include <Wire.h>

constexpr int SELECT_PIN=4, CLK_PIN=5, D0_PIN=6, RESET_PIN=11;
constexpr int SDA_PIN=12, SCL_PIN=13, TOUCH_RESET=14, IRQ_PIN=15;
volatile uint32_t changes=0;
bool busReady=false;
void IRAM_ATTR irqChange() { changes=changes+1; }

void shiftBits(uint32_t value,int bits) {
  for(int i=bits-1;i>=0;--i) {
    digitalWrite(D0_PIN,(value>>i)&1);
    delayMicroseconds(5);
    digitalWrite(CLK_PIN,HIGH);
    delayMicroseconds(5);
    digitalWrite(CLK_PIN,LOW);
  }
}

void startCommand(uint8_t reg,bool reading) {
  pinMode(D0_PIN,OUTPUT);
  digitalWrite(SELECT_PIN,LOW);
  delayMicroseconds(5);
  shiftBits((reading ? 0x03000000UL : 0x02000000UL) | (uint32_t(reg)<<8),32);
}

void finishCommand() {
  delayMicroseconds(5);
  digitalWrite(SELECT_PIN,HIGH);
  delayMicroseconds(10);
}

void writeReg(uint8_t reg,int value=-1) {
  startCommand(reg,false);
  if(value>=0) shiftBits(value,8);
  finishCommand();
}

uint8_t readReg(uint8_t reg,int bias) {
  startCommand(reg,true);
  pinMode(D0_PIN,bias);
  uint8_t result=0;
  for(int i=0;i<8;++i) {
    delayMicroseconds(10);
    digitalWrite(CLK_PIN,HIGH);
    delayMicroseconds(5);
    result=(result<<1)|digitalRead(D0_PIN);
    digitalWrite(CLK_PIN,LOW);
  }
  finishCommand();
  return result;
}

void report(const char *stage) {
  uint8_t a=readReg(0x0A,INPUT_PULLUP), b=readReg(0x0A,INPUT_PULLDOWN);
  uint8_t c=readReg(0x0C,INPUT_PULLUP), d=readReg(0x0C,INPUT_PULLDOWN);
  Serial.printf("%s | power=%02X/%02X format=%02X/%02X (pull up/down)\n",stage,a,b,c,d);
}

void runProbe() {
  digitalWrite(RESET_PIN,LOW);
  delay(50);
  digitalWrite(RESET_PIN,HIGH);
  delay(150);
  report("Reset");
  writeReg(0xFE,0x20); writeReg(0x19,0x10); writeReg(0x1C,0xA0);
  writeReg(0xFE,0); writeReg(0xC4,0x80); writeReg(0x3A,0x55);
  writeReg(0x35,0); writeReg(0x53,0x20); writeReg(0x51,0x28); writeReg(0x63,0xFF);
  // No address window required for forced black/white.
  writeReg(0x11); delay(150);
  writeReg(0x22); writeReg(0x29); delay(100);
  report("Awake");
  Serial.println("Watch for three white flashes");
  for(int i=0;i<3;++i) {
    writeReg(0x23); delay(500);
    writeReg(0x22); delay(500);
  }
  Serial.println("Tap repeatedly. Send r to repeat the display test.");
}

void setup() {
  pinMode(RESET_PIN,OUTPUT); digitalWrite(RESET_PIN,LOW);
  pinMode(SELECT_PIN,OUTPUT); digitalWrite(SELECT_PIN,HIGH);
  pinMode(CLK_PIN,OUTPUT); digitalWrite(CLK_PIN,LOW);
  pinMode(TOUCH_RESET,OUTPUT); digitalWrite(TOUCH_RESET,LOW);
  pinMode(IRQ_PIN,INPUT_PULLUP);
  Serial.begin(115200); delay(1500);
  Serial.println("PanelProbe 115200");
  runProbe();
  busReady=Wire.begin(SDA_PIN,SCL_PIN,50000);
  if(busReady) Wire.setTimeOut(25);
  else Serial.println("I2C initialization failed");
  digitalWrite(TOUCH_RESET,HIGH); delay(200);
  attachInterrupt(digitalPinToInterrupt(IRQ_PIN),irqChange,CHANGE);
}

void loop() {
  if(Serial.read()=='r') runProbe();
  static uint32_t last=0,prev=0;
  uint32_t now=millis(),n=changes;
  if(now-last<2000 && n==prev) { delay(2); return; }
  prev=n; last=now;
  report("Live");
  if(!busReady) return;
  int sda=digitalRead(SDA_PIN),scl=digitalRead(SCL_PIN);
  Wire.beginTransmission(0x15);
  int err=Wire.endTransmission();
  Serial.printf("Touch probe=%d (0=ACK) SDA=%d SCL=%d INT=%d changes=%lu\n",
                err,sda,scl,digitalRead(IRQ_PIN),(unsigned long)n);
  delay(50);
}
