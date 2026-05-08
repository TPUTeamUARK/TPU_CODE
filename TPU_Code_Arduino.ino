#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <AccelStepper.h>

#define DRIVER_ENABLE LOW

// LCD 
LiquidCrystal_I2C lcd(0x27,16,4);

//  BUTTONS 
const int buttonCycle = A1;
const int buttonSelect = A2;
const int buttonStop = A3;
volatile bool stopRequested = false;
bool cycleRunning = false;

// LIMIT SWITCHES 
#define H_HOME_SWITCH 22
#define V_HOME_SWITCH 23

// STEPPER PINS 
#define H_STEP_PIN 8
#define H_DIR_PIN 9
#define H_EN_PIN 2

#define V_STEP_PIN 10
#define V_DIR_PIN 11
#define V_EN_PIN 6

//  STEPPERS 
AccelStepper stepperH(AccelStepper::DRIVER,H_STEP_PIN,H_DIR_PIN);
AccelStepper stepperV(AccelStepper::DRIVER,V_STEP_PIN,V_DIR_PIN);

//HOME OFFSET 
#define V_HOME_OFFSET 3000
#define H_HOME_OFFSET 471

//Menu
int screenIndex = 0;
const int totalScreens = 5;
unsigned long agitateTime = 30000;

// Button State
bool lastCycleState = HIGH;
bool lastSelectState = HIGH;
bool lastStopState = HIGH;

// Debounce
const int debounceDelay = 10;

//setup 
void setup() {
  lcd.init();
  lcd.backlight();

  pinMode(buttonCycle,INPUT_PULLUP);
  pinMode(buttonSelect,INPUT_PULLUP);
  pinMode(buttonStop,INPUT_PULLUP);

  pinMode(H_HOME_SWITCH,INPUT_PULLUP);
  pinMode(V_HOME_SWITCH,INPUT_PULLUP);

  pinMode(H_EN_PIN,OUTPUT);
  pinMode(V_EN_PIN,OUTPUT);

  digitalWrite(H_EN_PIN,DRIVER_ENABLE);
  digitalWrite(V_EN_PIN,DRIVER_ENABLE);

  stepperH.setMaxSpeed(500);
  stepperH.setAcceleration(300);

  stepperV.setMaxSpeed(2000);
  stepperV.setAcceleration(300);

  lcd.clear();
  lcd.print("Initializing...");
  delay(1500);

  homeSystem();
  showScreen();
}

//loop function enables all the motors
void loop() {
  readButtons();
  stepperH.run();
  stepperV.run();
}

//button reading
void readButtons() {

  //  during cycle only allow stop button
  if (cycleRunning) {
    bool stopState = readButton(buttonStop);
    if(stopState == LOW && lastStopState == HIGH){
      stopRequested = true;
    }
    lastStopState = stopState;
    return;
  }

  bool cycleState = readButton(buttonCycle);
  bool selectState = readButton(buttonSelect);
  bool stopState = readButton(buttonStop);

  //CYCLE BUTTON
  if(cycleState == LOW && lastCycleState == HIGH) {
    screenIndex++;
    if(screenIndex >= totalScreens) screenIndex = 0;
    showScreen();
    delay(200);
  }

  //SELECT BUTTON
  if(selectState == LOW && lastSelectState == HIGH) {
    switch(screenIndex) {
      case 0: startCycle(); break;
      case 1: startCycle(); break;
      case 2: startCycle(); break;
      case 3: homeSystem(); break;
      case 4: testHorizontal(); break;
    }
    delay(200);
  }

  //STOP BUTTON
  if(stopState == LOW && lastStopState == HIGH){
    stopRequested = true;
  }

  lastCycleState = cycleState;
  lastSelectState = selectState;
  lastStopState = stopState;
}

//LCD MENU SCREEN
void showScreen() {
  lcd.clear();
  switch(screenIndex) {
    case 0: lcd.setCursor(0,0); lcd.print("Agitate Time"); lcd.setCursor(0,1); lcd.print("Demo"); agitateTime = 10000; break;
    case 1: lcd.setCursor(0,0); lcd.print("Agitate Time"); lcd.setCursor(0,1); lcd.print("60 Minutes"); agitateTime = 3600000; break;
    case 2: lcd.setCursor(0,0); lcd.print("Agitate Time"); lcd.setCursor(0,1); lcd.print("90 minutes"); agitateTime = 5400000; break;
    case 3: lcd.setCursor(0,0); lcd.print("Maintenance"); lcd.setCursor(0,1); lcd.print("ReHomeSystem"); break;
    case 4: lcd.setCursor(0,0); lcd.print("Maintenance"); lcd.setCursor(0,1); lcd.print("StepperMeasure"); break;
  }
}

//cycle run
void startCycle() {
  cycleRunning = true;

  lcd.clear();
  lcd.print("Cycle Running");

  if (checkStop()) {
    cycleRunning = false;
    return;
  }

  CycleRun(agitateTime);

  cycleRunning = false;

  if (stopRequested) return;

  lcd.clear();
  lcd.print("Cycle Complete");
  DelayFunc(2000);

  // wait for all buttons to be physically released
  while(digitalRead(buttonSelect) == LOW || digitalRead(buttonCycle) == LOW) {}
  delay(200);

  showScreen();
}

//runs both vertical and horizontal homing
void homeSystem() {
  lcd.clear(); lcd.print("Homing System");
  homeVerticalWithOffset();
  homeHorizontal();
  lcd.clear(); lcd.print("Homing Done");
  delay(1500);
}

//horizontal homing and then moves to horizontal offset
void homeHorizontal() {
  lcd.clear(); lcd.print("Home Horizontal");
  stepperH.setSpeed(100);

  while(readSwitch(H_HOME_SWITCH)) {
    stepperH.setSpeed(100);
    stepperH.run();
  }

  stepperH.stop();
  stepperH.setCurrentPosition(0);
  stepperH.moveTo(H_HOME_OFFSET);
}

//delay function
void DelayFunc(unsigned long ms) {
  unsigned long start = millis();
  while (millis() - start < ms) {
    stepperH.run();
    stepperV.run();
    if (cycleRunning) {
      bool stopState = readButton(buttonStop);
      if (stopState == LOW && lastStopState == HIGH) {
        stopRequested = true;
      }
      lastStopState = stopState;
    }
    if (checkStop()) return;
  }
}

//run to position with stoppable movement
void safeRunToPosition(AccelStepper &s) {
  while (s.distanceToGo() != 0) {
    s.run();
    stepperH.run();
    stepperV.run();
    if (cycleRunning) {
      bool stopState = readButton(buttonStop);
      if (stopState == LOW && lastStopState == HIGH) {
        stopRequested = true;
      }
      lastStopState = stopState;
    }
    if (checkStop()) return;
  }
}

//vertical homing function + moves to offset
void homeVerticalWithOffset() {
  lcd.clear(); lcd.print("Home Vertical");
  stepperV.setSpeed(-800);

  while(!readSwitch(V_HOME_SWITCH)) {
    stepperV.runSpeed();
  }

  stepperV.stop();
  stepperV.setCurrentPosition(0);
  delay(200);

  lcd.clear(); lcd.print("Move to Offset");
  stepperV.moveTo(V_HOME_OFFSET);

  while(stepperV.distanceToGo() != 0) {
    stepperV.run();
  }

  lcd.clear(); lcd.print("Vertical Ready");
  delay(1000);
}

//tests horizontal function
void testHorizontal() {
  lcd.clear(); lcd.print("Testing H Motor");
  stepperH.setSpeed(550);

  while(readSwitch(H_HOME_SWITCH)) {
    stepperH.runSpeed();
  }

  stepperH.stop();
  lcd.clear(); lcd.print("H Limit Hit");
  delay(3500);
  showScreen();
}

//debounce for checking if switch has already been pressed
bool readSwitch(int pin) {
  if(digitalRead(pin) == LOW) {
    delay(debounceDelay);
    if(digitalRead(pin) == LOW) return true;
  }
  return false;
}

bool readButton(int pin) {
  if(digitalRead(pin) == LOW) {
    delay(debounceDelay);
    if(digitalRead(pin) == LOW) return LOW;
  }
  return HIGH;
}

//checks to see if stop is requested
bool checkStop() {
  if (stopRequested) {
    stepperH.stop();
    stepperV.stop();

    while (stepperH.isRunning() || stepperV.isRunning()) {
      stepperH.run();
      stepperV.run();
    }

    lcd.clear();
    lcd.print("STOP REQUESTED");
    lcd.setCursor(0,1);
    lcd.print("Check Connections");
    lcd.setCursor(0,2);
    lcd.print("Press Confirm");

    while (digitalRead(buttonSelect) == HIGH) {
      // wait for confirm press
    }
    delay(200);
    stopRequested = false;
    cycleRunning = false;
    showScreen();
    return true;
  }
  return false;
}

// Run Cycle 
void CycleRun(unsigned long agitateTime) {

  const int stepDiff = 730;

  //pos1
  stepperH.moveTo(H_HOME_OFFSET);
  safeRunToPosition(stepperH);
  if (stopRequested) return;
  stepperV.moveTo(21500);
  safeRunToPosition(stepperV);
  if (stopRequested) return;
  DelayFunc(agitateTime);
  if (stopRequested) return;
  stepperV.moveTo(V_HOME_OFFSET);
  safeRunToPosition(stepperV);
  if (stopRequested) return;
  DelayFunc(20000);
  if (stopRequested) return;

  //pos2
  stepperH.moveTo(1200);
  safeRunToPosition(stepperH);
  if (stopRequested) return;
  DelayFunc(1000);
  if (stopRequested) return;
  stepperV.moveTo(21000);
  safeRunToPosition(stepperV);
  if (stopRequested) return;
  DelayFunc(agitateTime);
  if (stopRequested) return;
  stepperV.moveTo(V_HOME_OFFSET);
  safeRunToPosition(stepperV);
  if (stopRequested) return;

  //pos3
  stepperH.moveTo(1200 + stepDiff);
  safeRunToPosition(stepperH);
  if (stopRequested) return;
  DelayFunc(1000);
  if (stopRequested) return;
  stepperV.moveTo(21000);
  safeRunToPosition(stepperV);
  if (stopRequested) return;
  DelayFunc(agitateTime);
  if (stopRequested) return;
  stepperV.moveTo(V_HOME_OFFSET);
  safeRunToPosition(stepperV);
  if (stopRequested) return;

  //pos4
  stepperH.moveTo(1200 + 2 * stepDiff);
  safeRunToPosition(stepperH);
  if (stopRequested) return;
  DelayFunc(1000);
  if (stopRequested) return;
  stepperV.moveTo(21000);
  safeRunToPosition(stepperV);
  if (stopRequested) return;
  DelayFunc(agitateTime);
  if (stopRequested) return;
  stepperV.moveTo(V_HOME_OFFSET);
  safeRunToPosition(stepperV);
  if (stopRequested) return;

  //pos5
  stepperH.moveTo(1200 + 3 * stepDiff);
  safeRunToPosition(stepperH);
  if (stopRequested) return;
  DelayFunc(1000);
  if (stopRequested) return;
  stepperV.moveTo(21000);
  safeRunToPosition(stepperV);
  if (stopRequested) return;
  DelayFunc(agitateTime);
  if (stopRequested) return;
  stepperV.moveTo(V_HOME_OFFSET);
  safeRunToPosition(stepperV);
  if (stopRequested) return;

  //pos6
  stepperH.moveTo(1200 + 4 * stepDiff);
  safeRunToPosition(stepperH);
  if (stopRequested) return;
  DelayFunc(1000);
  if (stopRequested) return;
  stepperV.moveTo(21000);
  safeRunToPosition(stepperV);
  if (stopRequested) return;
  DelayFunc(agitateTime);
  if (stopRequested) return;
  stepperV.moveTo(V_HOME_OFFSET);
  safeRunToPosition(stepperV);
  if (stopRequested) return;

  //pos7
  stepperH.moveTo(1200 + 5 * stepDiff);
  safeRunToPosition(stepperH);
  if (stopRequested) return;
  DelayFunc(1000);
  if (stopRequested) return;
  stepperV.moveTo(21000);
  safeRunToPosition(stepperV);
  if (stopRequested) return;
  DelayFunc(agitateTime);
  if (stopRequested) return;
  stepperV.moveTo(V_HOME_OFFSET);
  safeRunToPosition(stepperV);
  if (stopRequested) return;

  //pos8
  stepperH.moveTo(1200 + 6 * stepDiff);
  safeRunToPosition(stepperH);
  if (stopRequested) return;
  DelayFunc(1000);
  if (stopRequested) return;
  stepperV.moveTo(21000);
  safeRunToPosition(stepperV);
  if (stopRequested) return;
  DelayFunc(agitateTime);
  if (stopRequested) return;
  stepperV.moveTo(V_HOME_OFFSET);
  safeRunToPosition(stepperV);
  if (stopRequested) return;

  //pos9
  stepperH.moveTo(1200 + 7 * stepDiff);
  safeRunToPosition(stepperH);
  if (stopRequested) return;
  DelayFunc(1000);
  if (stopRequested) return;
  stepperV.moveTo(21000);
  safeRunToPosition(stepperV);
  if (stopRequested) return;
  DelayFunc(agitateTime);
  if (stopRequested) return;
  stepperV.moveTo(V_HOME_OFFSET);
  safeRunToPosition(stepperV);
  if (stopRequested) return;

  //pos10
  stepperH.moveTo(1200 + 8 * stepDiff);
  safeRunToPosition(stepperH);
  if (stopRequested) return;
  DelayFunc(1000);
  if (stopRequested) return;
  stepperV.moveTo(21000);
  safeRunToPosition(stepperV);
  if (stopRequested) return;
  DelayFunc(agitateTime);
  if (stopRequested) return;
  stepperV.moveTo(V_HOME_OFFSET);
  safeRunToPosition(stepperV);

  stepperH.stop();
  stepperV.stop();
  stepperH.setCurrentPosition(stepperH.currentPosition());
  stepperV.setCurrentPosition(stepperV.currentPosition());
}
