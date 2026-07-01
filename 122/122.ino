#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <MPU6050.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// BUTTONS
#define BTN1 D5
#define BTN2 D6
#define BTN4 D4

// SENSOR
#define SHOCK_PIN D7
MPU6050 mpu;

// VARIABLES
int state = 0;
int tyreIndex = 0;
int pressure = 28;

String tyreTypes[] = {"street","touring","sport","offroad"};
String prediction = "0";

unsigned long lastPress[3] = {0,0,0};

// VIBRATION
float prev = 0;
float vibration = 0;

// LOADING
bool waiting = false;
unsigned long waitStart = 0;
int animFrame = 0;

void setup() {
  Serial.begin(115200);

  Wire.begin(D2, D1);  // OLED working

  pinMode(BTN1, INPUT_PULLUP);
  pinMode(BTN2, INPUT_PULLUP);
  pinMode(BTN4, INPUT_PULLUP);
  pinMode(SHOCK_PIN, INPUT);

  display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  display.clearDisplay();

  mpu.initialize();
}

void loop() {

  // MPU
  int16_t ax, ay, az;
  mpu.getAcceleration(&ax, &ay, &az);

  float current = sqrt(ax*ax + ay*ay + az*az) / 16384.0;
  vibration = abs(current - prev) * 5;
  prev = current;

  int shock = digitalRead(SHOCK_PIN);

  // BUTTONS
  if (state == 0 && digitalRead(BTN1) == LOW && millis() - lastPress[0] > 300) {
    tyreIndex = (tyreIndex + 1) % 4;
    lastPress[0] = millis();
  }

  if (state == 1 && digitalRead(BTN2) == LOW && millis() - lastPress[1] > 300) {
    pressure++;
    lastPress[1] = millis();
  }

  if (digitalRead(BTN4) == LOW && millis() - lastPress[2] > 300) {

    if (state == 0) {
      showSaved();
      state = 1;
    }

    else if (state == 1) {
      showSaved();
      state = 2;

      waiting = true;
      waitStart = millis();

      Serial.print(tyreTypes[tyreIndex]);
      Serial.print(",");
      Serial.print(pressure);
      Serial.print(",");
      Serial.print(vibration);
      Serial.print(",");
      Serial.println(shock);
    }

    else if (state == 2) {
      state = 0;
      prediction = "0";
    }

    lastPress[2] = millis();
  }

  // RECEIVE FROM PYTHON
  if (Serial.available()) {
    prediction = Serial.readStringUntil('\n');
    prediction.trim();
    waiting = false;
  }

  // TIMEOUT FIX
  if (waiting && millis() - waitStart > 3000) {
    waiting = false;
  }

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(WHITE);

  // ===== STEP 1 =====
  if (state == 0) {
    display.setCursor(0,0);
    display.println("STEP 1");

    display.setCursor(0,15);
    display.println("Select Tyre");

    display.setCursor(0,30);
    display.println(tyreTypes[tyreIndex]);

    // SENSOR VALUES
    display.setCursor(0,50);
    display.print("V:");
    display.print(vibration,2);
    display.print(" S:");
    display.print(shock);
  }

  // ===== STEP 2 =====
  else if (state == 1) {
    display.setCursor(0,0);
    display.println("STEP 2");

    display.setCursor(0,15);
    display.print("Tyre:");
    display.println(tyreTypes[tyreIndex]);

    display.setCursor(0,30);
    display.print("P:");
    display.println(pressure);

    // SENSOR VALUES
    display.setCursor(0,50);
    display.print("V:");
    display.print(vibration,2);
    display.print(" S:");
    display.print(shock);
  }

  // ===== STEP 3 =====
  else if (state == 2) {

    if (waiting) {
      display.setCursor(0,0);
      display.println("Predicting...");

      display.setCursor(0,20);
      display.print("[");
      for (int i = 0; i < 10; i++) {
        if (i == animFrame) display.print("#");
        else display.print(" ");
      }
      display.print("]");

      animFrame = (animFrame + 1) % 10;
    }

    else {

      int life = prediction.toInt();

      String status;
      String symbol;

      if (life > 15000) { status = "SAFE"; symbol = "+"; }
      else if (life > 7000) { status = "WARNING"; symbol = "!"; }
      else { status = "CRITICAL"; symbol = "X"; }

      int percent = map(life, 0, 20000, 0, 10);

      display.setCursor(0,0);
      display.println("Tyre Health");

      display.setCursor(0,10);
      display.println(tyreTypes[tyreIndex]);

      display.setCursor(0,20);
      display.print("LIFE:");
      display.println(life);

      // PROGRESS BAR
      display.setCursor(0,30);
      display.print("[");
      for (int i = 0; i < 10; i++) {
        if (i < percent) display.print("#");
        else display.print("-");
      }
      display.print("]");

      // SENSOR VALUES
      display.setCursor(0,40);
      display.print("V:");
      display.print(vibration,2);
      display.print(" S:");
      display.print(shock);

      display.setCursor(0,55);
      display.print(symbol);
      display.print(" ");
      display.println(status);
    }
  }

  display.display();
  delay(150);
}

// ===== SAVED SCREEN =====
void showSaved() {
  display.clearDisplay();
  display.setCursor(20,25);
  display.println("Saved!");
  display.display();
  delay(800);
}