#define BAUD_RATE                 2000000

// FPC 实际有效尺寸：12 × 32
#define ROW_COUNT                 12
#define COLUMN_COUNT              32

#define PIN_ADC_INPUT             A0

#define PIN_SHIFT_REGISTER_DATA   2
#define PIN_SHIFT_REGISTER_CLOCK  3

#define PIN_MUX_CHANNEL_0         4
#define PIN_MUX_CHANNEL_1         5
#define PIN_MUX_CHANNEL_2         6
#define PIN_MUX_CHANNEL_3         7

#define PIN_MUX_INHIBIT_0         8
#define PIN_MUX_INHIBIT_1         9

// 仅适用于 Arduino Uno / Nano / ATmega328P
// D2 -> PORTD bit 2
// D3 -> PORTD bit 3
#define SET_SR_DATA_HIGH()        PORTD |=  B00000100
#define SET_SR_DATA_LOW()         PORTD &= ~B00000100
#define SET_SR_CLK_HIGH()         PORTD |=  B00001000
#define SET_SR_CLK_LOW()          PORTD &= ~B00001000

#define ROWS_PER_MUX              16
#define CHANNEL_PINS_PER_MUX      4

// 关键：如果 FPC 12pin 接在采集板 16pin 的 pin 5~16，用 4
// 如果 FPC 12pin 接在采集板 16pin 的 pin 1~12，用 0
#define MUX_CHANNEL_OFFSET        4

// 保持旧代码的列扫描方式：先打一个高电平，再额外移一拍
// 如果发现列整体偏一格，可以把它改成 0
#define COLUMN_DUMMY_CLOCKS       1

#define ROW_SETTLE_US             5
#define COL_SETTLE_US             2

#ifndef cbi
#define cbi(sfr, bit) (_SFR_BYTE(sfr) &= ~_BV(bit))
#endif

#ifndef sbi
#define sbi(sfr, bit) (_SFR_BYTE(sfr) |= _BV(bit))
#endif


void setup()
{
  Serial.begin(BAUD_RATE);

  pinMode(PIN_ADC_INPUT, INPUT);

  pinMode(PIN_SHIFT_REGISTER_DATA, OUTPUT);
  pinMode(PIN_SHIFT_REGISTER_CLOCK, OUTPUT);

  pinMode(PIN_MUX_CHANNEL_0, OUTPUT);
  pinMode(PIN_MUX_CHANNEL_1, OUTPUT);
  pinMode(PIN_MUX_CHANNEL_2, OUTPUT);
  pinMode(PIN_MUX_CHANNEL_3, OUTPUT);

  pinMode(PIN_MUX_INHIBIT_0, OUTPUT);
  pinMode(PIN_MUX_INHIBIT_1, OUTPUT);

  SET_SR_DATA_LOW();
  SET_SR_CLK_LOW();

  // 默认关闭所有 MUX
  digitalWrite(PIN_MUX_INHIBIT_0, HIGH);
  digitalWrite(PIN_MUX_INHIBIT_1, HIGH);

  clearColumns();

  // ADC prescaler = CLK / 16
  sbi(ADCSRA, ADPS2);
  cbi(ADCSRA, ADPS1);
  cbi(ADCSRA, ADPS0);
}


void loop()
{
  // 帧头：Python 端用它同步
  Serial.write((uint8_t)0xAA);
  Serial.write((uint8_t)0x55);

  for (int row = 0; row < ROW_COUNT; row++)
  {
    setRow(row);
    delayMicroseconds(ROW_SETTLE_US);

    clearColumns();

    // 移入第一个高电平
    shiftColumn(true);

    // 与旧代码保持一致：额外移一拍
    for (int k = 0; k < COLUMN_DUMMY_CLOCKS; k++)
    {
      shiftColumn(false);
    }

    delayMicroseconds(COL_SETTLE_US);

    for (int col = 0; col < COLUMN_COUNT; col++)
    {
      int raw_reading = analogRead(PIN_ADC_INPUT);

      // 10-bit: 0~1023 -> 8-bit: 0~255
      uint8_t send_reading = (uint8_t)(raw_reading >> 2);

      Serial.write(send_reading);

      shiftColumn(false);
      delayMicroseconds(COL_SETTLE_US);
    }
  }
}


void setRow(int row_number)
{
  // row 0~11 映射到 MUX channel 4~15
  int mux_channel = row_number + MUX_CHANNEL_OFFSET;

  // 先关闭 MUX，避免切换地址时串扰
  digitalWrite(PIN_MUX_INHIBIT_0, HIGH);
  digitalWrite(PIN_MUX_INHIBIT_1, HIGH);

  for (int i = 0; i < CHANNEL_PINS_PER_MUX; i++)
  {
    if (bitRead(mux_channel, i))
    {
      digitalWrite(PIN_MUX_CHANNEL_0 + i, HIGH);
    }
    else
    {
      digitalWrite(PIN_MUX_CHANNEL_0 + i, LOW);
    }
  }

  delayMicroseconds(1);

  // 当前只用第一个 MUX
  digitalWrite(PIN_MUX_INHIBIT_0, LOW);

  // 不用第二个 MUX，保持禁用
  digitalWrite(PIN_MUX_INHIBIT_1, HIGH);
}


void shiftColumn(boolean is_first)
{
  if (is_first)
  {
    SET_SR_DATA_HIGH();
  }
  else
  {
    SET_SR_DATA_LOW();
  }

  SET_SR_CLK_HIGH();
  SET_SR_CLK_LOW();

  SET_SR_DATA_LOW();
}


void clearColumns()
{
  SET_SR_DATA_LOW();

  // 多打几个 clock，确保之前的高电平移出
  for (int i = 0; i < COLUMN_COUNT + 4; i++)
  {
    SET_SR_CLK_HIGH();
    SET_SR_CLK_LOW();
  }
}