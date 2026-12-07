#include <SPI.h>
#include <Wire.h>
#include <MFRC522.h>
#include <LiquidCrystal_I2C.h>
#include <Keypad.h>
#include <string.h>

const byte SS_PIN = 10;
const byte RST_PIN = 9;
const byte BUZZER_PIN = 5;

MFRC522 mfrc522(SS_PIN, RST_PIN);
LiquidCrystal_I2C lcd(0x27, 16, 2);

const byte ROWS = 2;
const byte COLS = 2;

char keys[ROWS][COLS] = {
  {'1', '2'},
  {'4', '5'}
};

byte rowPins[ROWS] = {A0, A1};
byte colPins[COLS] = {A2, A3};

Keypad keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

struct Item {
  const char* name;
  const char* uid;
  unsigned int price;
};

const Item items[] = {
  {"Tea",  "81B0FF06", 20},
  {"Milk", "651D1106", 30}
};

const byte ITEM_COUNT = sizeof(items) / sizeof(items[0]);
const unsigned int MAX_QUANTITY = 999;
const unsigned long CONFIRM_TIMEOUT = 10000UL;
const unsigned long READER_CHECK_INTERVAL = 2000UL;

unsigned int quantity[ITEM_COUNT] = {};
unsigned long billAmount = 0;
bool removeMode = false;

int pendingItem = -1;
unsigned long pendingSince = 0;

bool readerReady = false;
unsigned long lastReaderCheck = 0;

unsigned long messageStarted = 0;
unsigned long messageDuration = 0;

unsigned long buzzerStarted = 0;
unsigned int buzzerDuration = 0;

void beep(unsigned int duration = 100) {
  buzzerStarted = millis();
  buzzerDuration = duration;
  digitalWrite(BUZZER_PIN, HIGH);
}

void updateBuzzer() {
  if (buzzerDuration > 0 &&
      millis() - buzzerStarted >= buzzerDuration) {
    digitalWrite(BUZZER_PIN, LOW);
    buzzerDuration = 0;
  }
}

void showMode() {
  messageDuration = 0;
  lcd.clear();

  if (!readerReady) {
    lcd.print(F("RFID comm error"));
    lcd.setCursor(0, 1);
    lcd.print(F("See Serial log"));
    return;
  }

  lcd.print(removeMode ? F("MODE: REMOVE") : F("MODE: ADD ITEM"));
  lcd.setCursor(0, 1);
  lcd.print(F("Scan RFID tag"));
}

void showMessage(const __FlashStringHelper* firstLine,
                 const __FlashStringHelper* secondLine,
                 unsigned long duration = 1200UL) {
  lcd.clear();
  lcd.print(firstLine);
  lcd.setCursor(0, 1);
  lcd.print(secondLine);
  messageStarted = millis();
  messageDuration = duration;
}

void printBill() {
  Serial.print(F("Total: Rs "));
  Serial.println(billAmount);
}

void showTotal() {
  showMessage(F("TOTAL BILL:"), F("Rs "), 2000UL);
  lcd.print(billAmount);
  printBill();
  beep();
}

void resetCart() {
  for (byte i = 0; i < ITEM_COUNT; i++) {
    quantity[i] = 0;
  }

  billAmount = 0;
  removeMode = false;
  pendingItem = -1;

  showMessage(F("CART RESET"), F("Total: Rs 0"));
  Serial.println(F("Cart reset. Add mode."));
  beep();
}

void addItem(byte index) {
  if (quantity[index] >= MAX_QUANTITY) {
    showMessage(F("Quantity limit"), F("Max 999 per item"));
    beep(400);
    return;
  }

  quantity[index]++;
  billAmount += items[index].price;

  showMessage(F("Added: "), F("Qty:"));
  lcd.print(quantity[index]);
  lcd.print(F(" Rs:"));
  lcd.print(billAmount);
  lcd.setCursor(7, 0);
  lcd.print(items[index].name);

  Serial.print(F("Added: "));
  Serial.println(items[index].name);
  printBill();
  beep(120);
}

void removeItem(byte index) {
  if (quantity[index] == 0) {
    showMessage(F("Item not in cart"), F("Scan another"));
    beep(400);
    return;
  }

  quantity[index]--;
  billAmount -= items[index].price;

  showMessage(F("Removed: "), F("Qty left: "));
  lcd.print(quantity[index]);
  lcd.setCursor(9, 0);
  lcd.print(items[index].name);

  Serial.print(F("Removed: "));
  Serial.println(items[index].name);
  printBill();
  beep(120);
}

void cancelConfirmation() {
  pendingItem = -1;
  showMessage(F("Add cancelled"), F("Bill unchanged"));
  Serial.println(F("Duplicate addition cancelled."));
}

void handleKeypad() {
  char key = keypad.getKey();

  if (key == '4') {
    resetCart();
    return;
  }

  if (pendingItem >= 0) {
    if (key == '1') {
      byte index = (byte)pendingItem;
      pendingItem = -1;
      addItem(index);
    } else if (key == '2') {
      cancelConfirmation();
    }
    return;
  }

  switch (key) {
    case '1':
    case '2':
      removeMode = (key == '2');
      showMode();
      Serial.println(removeMode ? F("Remove mode") : F("Add mode"));
      beep();
      break;

    case '5':
      showTotal();
      break;
  }
}

void processCard(const char* uid) {
  for (byte i = 0; i < ITEM_COUNT; i++) {
    if (strcmp(uid, items[i].uid) != 0) {
      continue;
    }

    if (removeMode) {
      removeItem(i);
    } else if (quantity[i] == 0) {
      addItem(i);
    } else {
      pendingItem = i;
      pendingSince = millis();
      messageDuration = 0;

      lcd.clear();
      lcd.print(F("Add "));
      lcd.print(items[i].name);
      lcd.print(F(" again?"));
      lcd.setCursor(0, 1);
      lcd.print(F("1=Add 2=Cancel"));

      Serial.println(F("Duplicate tag. Press 1 or 2 within 10 seconds."));
      beep(400);
    }
    return;
  }

  showMessage(F("Unknown RFID"), F(""));
  for (byte i = 0; i < 16 && uid[i] != '\0'; i++) {
    lcd.print(uid[i]);
  }
  Serial.println(F("Tag not registered. See the UID above."));
  beep(400);
}

bool checkReader(bool logSuccess) {
  byte version = mfrc522.PCD_ReadRegister(MFRC522::VersionReg);
  byte secondVersion = mfrc522.PCD_ReadRegister(MFRC522::VersionReg);
  byte txControl = mfrc522.PCD_ReadRegister(MFRC522::TxControlReg);

  bool ready = version == secondVersion &&
               version != 0x00 &&
               version != 0xFF &&
               (txControl & 0x03) == 0x03;

  if (logSuccess || !ready) {
    Serial.print(F("RC522 Version1=0x"));
    Serial.print(version, HEX);
    Serial.print(F(" Version2=0x"));
    Serial.print(secondVersion, HEX);
    Serial.print(F(" TxControl=0x"));
    Serial.println(txControl, HEX);
  }

  return ready;
}

void initReader() {
  mfrc522.PCD_Init();
  delay(100);
  readerReady = checkReader(true);
  lastReaderCheck = millis();

  Serial.println(readerReady
      ? F("RC522 ready. Tap a tag.")
      : F("RC522 check failed. Retry in 2 seconds."));
}

void serviceReader() {
  if (millis() - lastReaderCheck < READER_CHECK_INTERVAL) {
    return;
  }

  lastReaderCheck = millis();

  if (!readerReady) {
    initReader();
    if (readerReady && pendingItem < 0) {
      showMode();
    }
    return;
  }

  if (!checkReader(false)) {
    readerReady = false;
    Serial.println(F("RC522 communication lost. Retrying."));
    if (pendingItem < 0) {
      showMode();
    }
  }
}

void pollRFID() {
  if (!readerReady || pendingItem >= 0 ||
      !mfrc522.PICC_IsNewCardPresent()) {
    return;
  }

  MFRC522::StatusCode status = mfrc522.PICC_Select(&mfrc522.uid);

  if (status != MFRC522::STATUS_OK) {
    Serial.print(F("Tag detected, UID read failed: "));
    Serial.println(mfrc522.GetStatusCodeName(status));
    return;
  }

  const char hexDigits[] = "0123456789ABCDEF";
  char uid[21];
  byte position = 0;

  for (byte i = 0; i < mfrc522.uid.size; i++) {
    byte value = mfrc522.uid.uidByte[i];
    uid[position++] = hexDigits[value >> 4];
    uid[position++] = hexDigits[value & 0x0F];
  }
  uid[position] = '\0';

  // Finish talking to the tag before logging, updating the LCD or beeping.
  status = mfrc522.PICC_HaltA();
  mfrc522.PCD_StopCrypto1();

  Serial.print(F("Scanned UID: "));
  Serial.println(uid);

  if (status != MFRC522::STATUS_OK) {
    Serial.print(F("Tag halt failed: "));
    Serial.println(mfrc522.GetStatusCodeName(status));
    showMessage(F("Lift tag away"), F("Then scan again"));
    beep(400);
    return;
  }

  processCard(uid);
}

void setup() {
  Serial.begin(9600);
  Serial.println(F("\nSMART TROLLEY RFID"));

  digitalWrite(BUZZER_PIN, LOW);
  pinMode(BUZZER_PIN, OUTPUT);

  pinMode(SS_PIN, OUTPUT);
  digitalWrite(SS_PIN, HIGH);
  SPI.begin();
  delay(100);
  initReader();

  Wire.begin();
  Wire.setWireTimeout(3000UL, true);
  lcd.init();
  lcd.backlight();

  showMode();
  Serial.println(F("1=Add 2=Remove 4=Reset 5=Total"));
}

void loop() {
  updateBuzzer();
  handleKeypad();

  if (pendingItem >= 0 && millis() - pendingSince >= CONFIRM_TIMEOUT) {
    cancelConfirmation();
  }

  if (messageDuration > 0 &&
      millis() - messageStarted >= messageDuration) {
    showMode();
  }

  serviceReader();
  pollRFID();
}
