/*
  EE-313 Power Electronics CEP - Arduino closed-loop buck converter
  Board  : Arduino UNO (ATmega328P, 16 MHz)
  PWM    : D9 (Timer1 OC1A) -> IR2112 HIN (pin 10), 31.37 kHz, 8-bit
  Sense  : A0 = Vin / 6      (R4 10k, R3 2k)
           A1 = Vout / 4.83  (R6 10k, R5 2.61k)
           A2 = setpoint potentiometer RV1 (2...12 V)
  Control: PI (PID_v1), Ts = 5 ms, duty limited to 230/255 (90 %)
  Display: SSD1306 128x64 OLED, I2C address 0x3C (A4 = SDA, A5 = SCL)
*/
#include <PID_v1.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ---------------- Pins ----------------
const uint8_t PIN_PWM  = 9;    // Timer1 OC1A -> IR2112 HIN
const uint8_t PIN_VIN  = A0;   // input-voltage divider
const uint8_t PIN_VOUT = A1;   // output-voltage divider
const uint8_t PIN_POT  = A2;   // setpoint knob

// ---------------- Scaling ----------------
const float VREF   = 5.00;                  // ADC reference = UNO 5 V rail (measure and enter)
const float K_VIN  = (10.0 + 2.0) / 2.0;    // 6.00
const float K_VOUT = (10.0 + 2.61) / 2.61;  // 4.83

// ---------------- Limits ----------------
const float  VSET_MIN  = 2.0;    // knob fully left  -> 2 V
const float  VSET_SPAN = 10.0;   // knob fully right -> 12 V
const float  VIN_TRIP  = 12.0;   // under-voltage trip  (IR2112 needs margin)
const float  VIN_OK    = 13.0;   // restart level (1 V hysteresis)
const float  VOUT_TRIP = 14.0;   // over-voltage trip
const float  VOUT_OK   = 13.0;   // restart level
const double DUTY_MAX  = 230;    // 90 % -> >= 3.1 us off-time to recharge bootstrap C3
const float  RAMP_STEP = 0.02;   // soft start: 0.02 V every 5 ms = 4 V/s

// ---------------- Controller ----------------
double Setpoint = 0, Input = 0, Output = 0;
double Kp = 4.0;     // counts per volt of error
double Ki = 150.0;   // counts per volt-second
double Kd = 0.0;     // derivative not used (noisy ADC, slow plant)
PID pid(&Input, &Output, &Setpoint, Kp, Ki, Kd, DIRECT);

Adafruit_SSD1306 oled(128, 64, &Wire, -1);

float vin = 0, vout = 0, vtarget = 0;
bool  fault = false;
const char* faultMsg = "";
unsigned long tDisplay = 0, tRamp = 0;

// Average four ADC readings and convert to volts at the divider input
float readVolts(uint8_t pin, float gain) {
  long sum = 0;
  for (uint8_t i = 0; i < 4; i++) sum += analogRead(pin);
  return (sum / 4.0) * VREF / 1023.0 * gain;
}

void setup() {
  pinMode(PIN_PWM, OUTPUT);
  analogWrite(PIN_PWM, 0);                       // MOSFET off during start-up

  // Timer1 stays in the Arduino default 8-bit phase-correct mode;
  // prescaler 1 gives f = 16 MHz / (2 x 255) = 31.37 kHz on D9/D10
  TCCR1B = (TCCR1B & 0b11111000) | 0b00000001;

  Serial.begin(115200);
  Wire.setClock(400000);                         // fast I2C: shorter display updates
  if (!oled.begin(SSD1306_SWITCHCAPVCC, 0x3C)) Serial.println(F("OLED not found"));
  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextSize(1);
  oled.setCursor(0, 0);
  oled.println(F("EE-313 Buck converter"));
  oled.println(F("Starting..."));
  oled.display();
  delay(10);

  pid.SetOutputLimits(0, DUTY_MAX);
  pid.SetSampleTime(5);                          // control period 5 ms
  pid.SetMode(AUTOMATIC);
}

void loop() {
  // 1. Measure
  vin     = readVolts(PIN_VIN, K_VIN);
  vout    = readVolts(PIN_VOUT, K_VOUT);
  vtarget = VSET_MIN + VSET_SPAN * (analogRead(PIN_POT) / 1023.0);

  // 2. Protection with hysteresis
  if (!fault && (vin < VIN_TRIP || vout > VOUT_TRIP)) {
    fault    = true;
    faultMsg = (vin < VIN_TRIP) ? "FAULT: Vin low" : "FAULT: Vout high";
    pid.SetMode(MANUAL);
    Output = 0;
    analogWrite(PIN_PWM, 0);                     // switch off immediately
    Setpoint = 0;                                // next start uses the soft start
  } else if (fault && vin >= VIN_OK && vout < VOUT_OK) {
    fault  = false;
    Output = 0;
    pid.SetMode(AUTOMATIC);                      // bumpless restart from 0 % duty
  }

  // 3. Regulate
  if (!fault) {
    if (millis() - tRamp >= 5) {                 // soft start and smooth setpoint increase
      tRamp = millis();
      if (Setpoint < vtarget) Setpoint = min((double)vtarget, Setpoint + RAMP_STEP);
      else                    Setpoint = vtarget; // decreases apply at once
    }
    Input = vout;
    if (pid.Compute()) analogWrite(PIN_PWM, (int)Output);   // runs every 5 ms
  }

  // 4. Display and serial log every 250 ms
  if (millis() - tDisplay >= 250) {
    tDisplay = millis();
    oled.clearDisplay();
    oled.setTextSize(1);
    oled.setCursor(0, 0);
    oled.print(F("Vin : ")); oled.print(vin, 2);     oled.println(F(" V"));
    oled.print(F("Vset: ")); oled.print(vtarget, 2); oled.println(F(" V"));
    oled.print(F("Duty: ")); oled.print(Output * 100.0 / 255.0, 1); oled.println(F(" %"));
    oled.setCursor(0, 36);
    if (fault) {
      oled.println(faultMsg);
    } else {
      oled.setTextSize(2);
      oled.print(vout, 2); oled.print(F(" V"));
    }
    oled.display();
    Serial.print(vin); Serial.print(',');
    Serial.print(vout); Serial.print(',');
    Serial.println(Output);                      // CSV for plotting step responses
  }
}
