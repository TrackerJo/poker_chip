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
DMA_ATTR static uint8_t rowBytes[SIDE*2];
volatile bool pending=false;
void IRAM_ATTR touchIRQ() { pending=true; }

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
  for(int i=0;i<width;i++) {
    rowBytes[2*i]=color>>8;
    rowBytes[2*i+1]=color&255;
  }
  rangeLCD(0x2A,x+X_OFFSET,x+width-1+X_OFFSET);
  for(int j=y;j<y+height;j++) {
    rangeLCD(0x2B,j,j);
    sendLCD(0x2C,rowBytes,width*2,true);
  }
}
void initLCD() {
  spi_bus_config_t bus={};
  bus.mosi_io_num=DATA0; bus.miso_io_num=DATA1;
  bus.quadwp_io_num=DATA2; bus.quadhd_io_num=DATA3;
  bus.sclk_io_num=CLOCK_PIN;
  bus.data4_io_num=bus.data5_io_num=bus.data6_io_num=bus.data7_io_num=-1;
  bus.max_transfer_sz=sizeof(rowBytes);
  ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST,&bus,SPI_DMA_CH_AUTO));
  spi_device_interface_config_t dev={};
  dev.command_bits=8; dev.address_bits=24;
  dev.mode=0; dev.clock_speed_hz=8000000; dev.spics_io_num=CS;
  dev.flags=SPI_DEVICE_HALFDUPLEX; dev.queue_size=1;
  ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST,&dev,&lcd));
  digitalWrite(LCD_RST,HIGH); delay(120);
  // Supplier QSPI sequence, brightness reduced from FF for initial bench test.
  command(0xFE,0x20); command(0x19,0x10); command(0x1C,0xA0);
  command(0xFE,0); command(0xC4,0x80); command(0x3A,0x55);
  command(0x35,0); command(0x53,0x20); command(0x51,0x28); command(0x63,0xFF);
  rangeLCD(0x2A,6,471); rangeLCD(0x2B,0,465);
  command(0x11,0); delay(120); command(0x29,0); delay(30);
}
bool touchRead(uint8_t reg,uint8_t *buf,size_t len) {
  Wire.beginTransmission(TOUCH); Wire.write(reg);
  if(Wire.endTransmission(false)!=0) return false;
  if(Wire.requestFrom(TOUCH,len)!=len) return false;
  for(size_t i=0;i<len;i++) buf[i]=Wire.read();
  return true;
}
void setup() {
  pinMode(LCD_RST,OUTPUT); digitalWrite(LCD_RST,LOW);
  pinMode(TP_RST,OUTPUT); digitalWrite(TP_RST,LOW);
  pinMode(TP_INT,INPUT_PULLUP);
  Serial.begin(115200); delay(500);
  Serial.println("ScreenTest starting");
  initLCD();
  Serial.println("Sending red, green, blue. Check the panel visually.");
  for(uint16_t color : {0xF800,0x07E0,0x001F}) {
    paint(0,0,SIDE,SIDE,color); delay(850);
  }
  paint(0,0,SIDE,SIDE,0);
  paint(193,193,80,80,0xFFFF);
  Wire.begin(TP_SDA,TP_SCL,100000);
  digitalWrite(TP_RST,HIGH); delay(200);
  attachInterrupt(digitalPinToInterrupt(TP_INT),touchIRQ,FALLING);
  uint8_t id[4];
  if(touchRead(0xA7,id,4))
    Serial.printf("Touch at 0x15: %02X %02X %02X %02X\n",id[0],id[1],id[2],id[3]);
  else Serial.println("No touch ID at 0x15. Try tapping. Check touch wiring if silent.");
  Serial.println("Tap anywhere. Each tap toggles the center square.");
}
void loop() {
  static bool down=false,white=true;
  static uint32_t lastRead=0,lastOK=0;
  uint32_t now=millis();
  if(now-lastOK>180) down=false;
  if(now-lastRead>=15 && (pending || !digitalRead(TP_INT) || down || now-lastRead>=100)) {
    pending=false; lastRead=now;
    uint8_t data[15];
    if(touchRead(0,data,sizeof(data))) {
      lastOK=now;
      bool pressed=(data[2]&15)>0 && !(data[3]&0x40) && (data[5]>>4)<=1;
      if(pressed && !down) {
        int x=((data[3]&15)<<8)|data[4], y=((data[5]&15)<<8)|data[6];
        Serial.printf("Tap x=%d y=%d\n",x,y);
        white=!white;
        paint(193,193,80,80,white ? 0xFFFF : 0x07FF);
      }
      down=pressed;
    }
  }
  delay(2);
}
