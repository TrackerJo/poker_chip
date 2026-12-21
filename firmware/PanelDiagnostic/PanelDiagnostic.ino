// Tailor Pixels TOH143XRT-01CG2, CO5300 QSPI + CST820. ESP32-S3 Arduino 3.x.
// Use the COM socket and Serial Monitor at 115200. No external libraries.
#include <Arduino.h>
#include <Wire.h>
#include "driver/spi_master.h"

constexpr int CS=4, CLOCK_PIN=5, DATA0=6, DATA1=7, DATA2=8, DATA3=10;
constexpr int LCD_RST=11, TP_SDA=12, TP_SCL=13, TP_RST=14, TP_INT=15;
constexpr int SIDE=466, X_OFFSET=6;
constexpr uint8_t TOUCH=0x15;
spi_device_handle_t lcd;
DMA_ATTR static uint8_t pairBytes[SIDE*2*2];
volatile bool pending=false;
volatile uint32_t edges=0;
void IRAM_ATTR touchIRQ() { pending=true; edges=edges+1; }

void sendLCD(uint8_t reg, const uint8_t *data, size_t count, bool quad=false) {
  spi_transaction_t tr={};
  tr.cmd=quad ? 0x32 : 0x02;
  tr.addr=uint32_t(reg)<<8;
  tr.flags=quad ? SPI_TRANS_MODE_QIO : 0;
  tr.length=count*8;
  tr.tx_buffer=data;
  ESP_ERROR_CHECK(spi_device_transmit(lcd,&tr));
}
void command(uint8_t reg,uint8_t value) { sendLCD(reg,&value,1); }
void rangeLCD(uint8_t reg,int first,int last) {
  uint8_t b[]={uint8_t(first>>8),uint8_t(first),uint8_t(last>>8),uint8_t(last)};
  sendLCD(reg,b,4);
}
void paint(int x,int y,int width,int height,uint16_t color) {
  // CO5300 CASET/RASET (pp. 159, 161): even origins and extents.
  if ((x|y|width|height)&1 || x<0 || y<0 || width<=0 || height<=0 ||
      x+width>SIDE || y+height>SIDE) {
    Serial.println("Invalid panel window");
    return;
  }
  for(int i=0;i<2*width;i++) {
    pairBytes[2*i]=color>>8;
    pairBytes[2*i+1]=color&255;
  }
  rangeLCD(0x2A,x+X_OFFSET,x+width-1+X_OFFSET);
  for(int j=y;j<y+height;j+=2) {
    rangeLCD(0x2B,j,j+1);
    sendLCD(0x2C,pairBytes,width*4,true);
  }
}
void initLCD() {
  spi_bus_config_t bus={};
  bus.mosi_io_num=DATA0; bus.miso_io_num=DATA1;
  bus.quadwp_io_num=DATA2; bus.quadhd_io_num=DATA3;
  bus.sclk_io_num=CLOCK_PIN;
  bus.data4_io_num=bus.data5_io_num=bus.data6_io_num=bus.data7_io_num=-1;
  bus.flags=SPICOMMON_BUSFLAG_MASTER | SPICOMMON_BUSFLAG_QUAD;
  bus.max_transfer_sz=sizeof(pairBytes);
  ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST,&bus,SPI_DMA_CH_AUTO));
  spi_device_interface_config_t dev={};
  dev.command_bits=8; dev.address_bits=24;
  dev.mode=0; dev.clock_speed_hz=2000000; dev.spics_io_num=CS;
  dev.flags=SPI_DEVICE_HALFDUPLEX; dev.queue_size=1;
  ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST,&dev,&lcd));
  delay(20);
  digitalWrite(LCD_RST,HIGH); delay(150);
  // Supplier QSPI sequence, brightness reduced from FF for initial bench test.
  command(0xFE,0x20); command(0x19,0x10); command(0x1C,0xA0);
  command(0xFE,0); command(0xC4,0x80); command(0x3A,0x55);
  command(0x35,0); command(0x53,0x20); command(0x51,0x28); command(0x63,0xFF);
  rangeLCD(0x2A,6,471); rangeLCD(0x2B,0,465);
  command(0x11,0); delay(120);
  paint(0,0,SIDE,SIDE,0);
  command(0x29,0); delay(50);
}
bool touchRead(uint8_t reg,uint8_t *buf,size_t len) {
  Wire.beginTransmission(TOUCH); Wire.write(reg);
  if(Wire.endTransmission(false)!=0) return false;
  if(Wire.requestFrom(TOUCH,len)!=len) return false;
  for(size_t i=0;i<len;i++) buf[i]=Wire.read();
  return true;
}
bool touchReady=false;
void setup() {
  pinMode(LCD_RST,OUTPUT); digitalWrite(LCD_RST,LOW);
  pinMode(TP_RST,OUTPUT); digitalWrite(TP_RST,LOW);
  pinMode(TP_INT,INPUT_PULLUP);
  Serial.begin(115200); delay(500);
  Serial.println("PanelDiagnostic 2 MHz / 115200");
  if(!Wire.begin(TP_SDA,TP_SCL,100000)) {
    Serial.println("I2C setup failed");
  } else {
    Wire.setTimeOut(25);
    touchReady=true;
  }
  digitalWrite(TP_RST,HIGH); delay(200);
  attachInterrupt(digitalPinToInterrupt(TP_INT),touchIRQ,FALLING);
  if(touchReady) {
    Wire.beginTransmission(TOUCH);
    Serial.printf("Touch 0x15 probe=%u (0=ACK), SDA=%d SCL=%d\n",
                  Wire.endTransmission(),digitalRead(TP_SDA),digitalRead(TP_SCL));
  }
  Serial.println("Initializing display (SPI writes have no acknowledgement)");
  initLCD();
  // ALLPON tests the command path without relying on RAM pixel data.
  Serial.println("Watch for white, then red, green, blue");
  sendLCD(0x23,nullptr,0);
  delay(600);
  sendLCD(0x13,nullptr,0);
  delay(100);
  for(uint16_t color : {0xF800,0x07E0,0x001F}) {
    paint(0,0,SIDE,SIDE,color); delay(850);
  }
  paint(0,0,SIDE,SIDE,0);
  paint(192,192,82,82,0xFFFF);
  Serial.println("Tap to toggle the square. Press EN to repeat the test.");
}
void loop() {
  static bool down=false,white=true;
  static uint32_t lastRead=0,lastOK=0,lastLog=0,reads=0;
  uint32_t now=millis();
  if(now-lastLog>=3000) {
    Serial.printf("Alive | INT edges=%lu | successful touch reads=%lu\n",
                  (unsigned long)edges,(unsigned long)reads);
    lastLog=now;
  }
  if(now-lastOK>180) down=false;
  if(touchReady && now-lastRead>=15 && (pending || down || now-lastRead>=100)) {
    pending=false; lastRead=now;
    uint8_t data[7];
    if(touchRead(0,data,sizeof(data))) {
      reads++;
      lastOK=now;
      // Tentative CST8xx report layout. Preserve raw bytes for diagnosis.
      bool pressed=(data[2]&15)==1 && !(data[3]&0x40);
      if(pressed && !down) {
        int x=((data[3]&15)<<8)|data[4], y=((data[5]&15)<<8)|data[6];
        Serial.printf("Tap x=%d y=%d\n",x,y);
        white=!white;
        paint(192,192,82,82,white ? 0xFFFF : 0x07FF);
      }
      if(pressed!=down || reads==1 || (reads%20)==0) {
        Serial.print("Raw");
        for(uint8_t b : data) Serial.printf(" %02X",b);
        Serial.println();
      }
      down=pressed;
    }
  }
  delay(2);
}
