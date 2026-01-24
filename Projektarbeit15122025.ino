//Hinzufügen aller benötigten Libraries
#include <TFT_eSPI.h>     
#include <SPI.h>
#include <Wire.h>
#include <RTClib.h>
#include <SD.h>

TFT_eSPI tft = TFT_eSPI();
RTC_DS3231 rtc;

// Definition der Pins für den Scanner
#define SCANNER_RX 16
#define SCANNER_TX 17

// Definition der Pins für die Taster
#define BUTTON_DELETE 32
#define BUTTON_EXPORT 33

// Definition der Pins und Parameter für die Batteriemessung
#define BATTERY_PIN 34
#define R1 100000.0
#define R2 33000.0
float BATTERY_FULL = 4.4; 
float BATTERY_EMPTY = 3.3;

// Definition der Pins für die SD-Karte
#define SD_CS 5
bool sdInitialized = false;

// Definition der Barcode-Erfassung
#define MAX_BARCODES 100
char barcodeList[MAX_BARCODES][32]; 
char barcodeTime[MAX_BARCODES][9];  
char barcodeDate[MAX_BARCODES][11]; 
int barcodeCount = 0;

// Barcode-Eingabepuffer
char barcodeBuffer[32] = "";

// Entprellung (Verhinderung von ungewollter Mehrfachauslösung) der Taster
unsigned long lastDeletePress = 0;
unsigned long lastExportPress = 0;
const unsigned long debounceDelay = 250;

String prevTime = "";

//Hier wird alles nur einmal beim einschalten durchgeführt, Definiert den "Ausgangszustand"
void setup() {
  Serial.begin(115200);
  Serial2.begin(9600, SERIAL_8N1, SCANNER_RX, SCANNER_TX);

  pinMode(BUTTON_DELETE, INPUT_PULLUP);
  pinMode(BUTTON_EXPORT, INPUT_PULLUP);

  //Initialisierung des Displays
  tft.init();
  tft.invertDisplay(false);
  tft.setRotation(3);
  tft.fillScreen(TFT_BLACK); 

  //Initialisierung der RTC
  Wire.begin();
  if (!rtc.begin()) {
    Serial.println("RTC Fehler");
    while (true);
  }

//  rtc.adjust(DateTime(2026, 1, 24, 19, 19, 0 )); //Hier wird die gewünschte Uhrzeit eingegeben (Idealerweise aktuelle Zeit + 1 Min), dann das Programm aufgespielt, 
                                                  //zur entsprechenden Zeit ein Reset durchgeführt, die Zeile dann auskommentiert und das Programm erneut aufgespielt

  if (SD.begin(SD_CS)) sdInitialized = true;

  drawLayout();
  updateScreen();
}

//Definiert die Kopf- und Fußzeile des Programms
void drawLayout() {
  
  tft.fillRect(0, 0, 480, 40, TFT_DARKGREY);
  tft.drawFastHLine(0, 40, 480, TFT_WHITE); 

  
  tft.fillRect(0, 280, 480, 40, TFT_DARKGREY);
  tft.drawFastHLine(0, 280, 480, TFT_WHITE); 
  
  showStatus("System Bereit", TFT_WHITE);
}
//Zeichnet das Batterie-Icon
void drawBatteryIcon(int x, int y, float voltage) {
  float percent = (voltage - BATTERY_EMPTY) / (BATTERY_FULL - BATTERY_EMPTY);
  percent = constrain(percent, 0.0, 1.0);
  int pInt = (int)(percent * 100);

 
  tft.drawRect(x, y, 40, 20, TFT_WHITE);
  tft.fillRect(x + 40, y + 5, 3, 10, TFT_WHITE); 

  
  tft.fillRect(x + 2, y + 2, 36, 16, TFT_DARKGREY); 

  //Definition der Farben je nach Batteriezustand (>50% = Grün, >20% = Gelb, <20% = Rot)
  uint16_t color;
  if (pInt > 50) {
    color = 0x07E0; 
  } else if (pInt > 20) {
    color = 0xFFE0; 
  } else {
    color = 0xF800; 
  }

 
  int barWidth = (int)(36 * percent);
  if (barWidth > 0) {
    tft.fillRect(x + 2, y + 2, barWidth, 16, color);
  }

  // Angabe des errechneten %-Wert 
  tft.setTextColor(TFT_WHITE, TFT_DARKGREY);
  tft.setTextSize(2);
  tft.setCursor(x - 55, y + 3);
  tft.printf("%3d%%", pInt);
}

//Hier wird alles in einer SChleife abgespielt
void loop() {
  DateTime now = rtc.now();    //Uhrzeit wird von der RTC eingeholt
  
  char dateBuf[11];
  sprintf(dateBuf, "%02d.%02d.%04d", now.day(), now.month(), now.year());        //Widergabe des Datums
  char timeBuf[9];
  sprintf(timeBuf, "%02d:%02d:%02d", now.hour(), now.minute(), now.second());    //Wiedergabe der Uhrzeit

  if (String(timeBuf) != prevTime) {
    tft.setTextColor(TFT_WHITE, TFT_DARKGREY);
    tft.setCursor(10, 12);
    tft.printf("%s  %s", dateBuf, timeBuf);
    
    float v = (analogRead(BATTERY_PIN) / 4095.0 * 3.3 * 1.1) * (R1 + R2) / R2;   //Berechnung des Batteriestands
    drawBatteryIcon(420, 10, v);
    prevTime = String(timeBuf);
  }


  while (Serial2.available()) {              //Ansteuerung der seriellen Schnittstelle und Empfang von Daten vom Scanner
    char c = Serial2.read();
    if (c == '\n' || c == '\r') {
      if (strlen(barcodeBuffer) > 0) {
        if (barcodeCount < MAX_BARCODES) {
          strncpy(barcodeList[barcodeCount], barcodeBuffer, 31);
          sprintf(barcodeTime[barcodeCount], "%02d:%02d:%02d", now.hour(), now.minute(), now.second());    
          sprintf(barcodeDate[barcodeCount], "%04d-%02d-%02d", now.year(), now.month(), now.day());        //Erstellung des Zeitstempels für die Erfassung
          barcodeCount++;
          updateScreen();
        }
        barcodeBuffer[0] = '\0';
      }
    } else if (isprint(c) && strlen(barcodeBuffer) < 31) {
      int len = strlen(barcodeBuffer);
      barcodeBuffer[len] = c;
      barcodeBuffer[len + 1] = '\0';
    }
  }

  
  if (digitalRead(BUTTON_DELETE) == LOW && millis() - lastDeletePress > debounceDelay) {    //Funktion des "Löschen"-Buttons
    lastDeletePress = millis();
    if (barcodeCount > 0) {
      barcodeCount--;
      updateScreen();
    }
  }

  if (digitalRead(BUTTON_EXPORT) == LOW && millis() - lastExportPress > debounceDelay) {    //Funktion des "Export"-Buttons
    lastExportPress = millis();
    showStatus("Exportiere auf SD...", TFT_YELLOW);
    if (exportCSV(now)) showStatus("Export OK!", TFT_GREEN);
    else showStatus("SD-Fehler!", TFT_RED);
  }
}

void showStatus(const char* msg, uint16_t color) {     //Anzeige des Export-Status
  tft.fillRect(5, 285, 470, 30, TFT_DARKGREY);
  tft.setTextColor(color, TFT_DARKGREY);
  tft.setCursor(10, 292);
  tft.setTextSize(2);
  tft.print(msg);
}

void updateScreen() {                                 //Definition der Hintergrund- und Textfarbe auf dem 
  tft.fillRect(0, 41, 480, 239, TFT_BLACK); 
  tft.setTextColor(TFT_WHITE, TFT_BLACK); 
  tft.setTextSize(2);

  const int maxLines = 9;                               //Scrollen wenn die Liste zu lang wird
  int startIndex = (barcodeCount > maxLines) ? barcodeCount - maxLines : 0;

  int y = 55;
  for (int i = startIndex; i < barcodeCount; i++) {
    tft.setCursor(15, y);
    tft.printf("%d. %s", i + 1, barcodeList[i]);
    y += 25;
  }
}

//Alles was den Export betrifft
bool exportCSV(DateTime now) {
  if (!sdInitialized) sdInitialized = SD.begin(SD_CS);      //Prüft ob die SD Karte Initialisert wurde
  if (!sdInitialized) return false;

  char filename[32];
  sprintf(filename, "/Einsatz_%04d%02d%02d%02d%02d.csv", now.year(), now.day(), now.month(), now.hour(), now.minute());    //Schreiben des Dateinamens mit Datum und Uhrzeit
  File file = SD.open(filename, FILE_WRITE);
  if (file) {
    for (int i = 0; i < barcodeCount; i++) {
      file.printf("%s,%s,%s\n", barcodeDate[i], barcodeTime[i], barcodeList[i]);    
      yield(); 
    }
    file.close();
    return true;
  }
  return false;
}
