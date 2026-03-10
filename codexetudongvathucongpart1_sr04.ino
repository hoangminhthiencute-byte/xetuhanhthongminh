#include <ESP32Servo.h>
#include <NewPing.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// THÊM THƯ VIỆN BLE CHO IPHONE
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

// ==== ĐỊNH NGHĨA UUID CHO DỊCH VỤ BLE ====
// Bạn có thể dùng các trang web tạo UUID online để có số ngẫu nhiên
#define SERVICE_UUID        "4fafc201-1fb5-459e-8fcc-c5c9c331914b"
#define CHARACTERISTIC_UUID "beb5483e-36e1-4688-b7f5-ea07361b26a8"

// ==== BIẾN TOÀN CỤC ====
bool isManualMode = false;      // Bắt đầu ở chế độ Tự động
bool isMovingForward = false;   // Biến trạng thái LCD cho chế độ tự động
volatile char bleCommand = 0; // Biến cờ để lưu lệnh BLE

// ==== KHAI BÁO CHÂN ====
#define IN1 26
#define IN2 25
#define IN3 33
#define IN4 32
#define ENA 27
#define ENB 14

#define TRIG_PIN 13
#define ECHO_PIN 12
#define SERVO_PIN 23

#define MAX_DISTANCE 200
#define SAFE_DISTANCE 30 

// ==== THƯ VIỆN & BIẾN ĐIỀU KHIỂN XE ====
Servo servo;
NewPing sonar(TRIG_PIN, ECHO_PIN, MAX_DISTANCE);
LiquidCrystal_I2C lcd(0x27, 16, 2);

int speedMotor = 130;
int turnSpeed = 200; 
int servoCenter = 90;
int servoLeft = 150;
int servoRight = 30;


// ==== LỚP (CLASS) XỬ LÝ SỰ KIỆN BLE ====
// Lớp này sẽ được gọi tự động khi iPhone gửi dữ liệu
class MyCallbacks: public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *pCharacteristic) {
        std::string value = pCharacteristic->getValue();

        if (value.length() > 0) {
            char cmd = value[0]; // Lấy ký tự đầu tiên
            Serial.print("Nhan lenh BLE: "); Serial.println(cmd);
            bleCommand = cmd; // Đặt lệnh vào biến cờ
        }
    }
};

// ==== KHỞI TẠO ====
void setup() {
  Serial.begin(115200);
  lcd.init();
  lcd.backlight();

  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);
  pinMode(ENA, OUTPUT);
  pinMode(ENB, OUTPUT);

  servo.attach(SERVO_PIN);
  servo.write(servoCenter);
  delay(500);

  // --- BẮT ĐẦU CÀI ĐẶT BLE (THAY CHO BLUETOOTH CLASSIC) ---
  Serial.println("Khoi dong BLE...");
  BLEDevice::init("ESP32_XeBLE"); // Tên xe của bạn sẽ hiển thị trên iPhone
  
  BLEServer *pServer = BLEDevice::createServer();
  BLEService *pService = pServer->createService(SERVICE_UUID);

  BLECharacteristic *pCharacteristic = pService->createCharacteristic(
                                         CHARACTERISTIC_UUID,
                                         BLECharacteristic::PROPERTY_WRITE
                                       );
  pCharacteristic->setCallbacks(new MyCallbacks()); // Gắn hàm xử lý sự kiện

  pService->start();
  
  BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(SERVICE_UUID);
  pAdvertising->setScanResponse(true);
  pAdvertising->setMinPreferred(0x06);
  pAdvertising->setMinPreferred(0x12);
  BLEDevice::startAdvertising();
  
  Serial.println("BLE da bat. Hay ket noi bang app (vi du: LightBlue)!");
  // --- KẾT THÚC CÀI ĐẶT BLE ---
  
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Xe tranh vat ESP32");
  lcd.setCursor(0, 1);
  lcd.print("Dang khoi dong...");
  delay(2000);
  
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Che do: Tu Dong");
  lcd.setCursor(0, 1);
  lcd.print("Cho ket noi BLE..."); // Hiển thị thông báo chờ
}

// ==== CHU TRÌNH CHÍNH (BỘ ĐIỀU KHIỂN CHẾ ĐỘ) ====
void loop() {
  
  // 1. Luôn luôn kiểm tra xem có lệnh BLE mới không
  if (bleCommand != 0) {
    char cmd = bleCommand; // Sao chép lệnh ra
    bleCommand = 0;       // Xóa cờ ngay lập tức

    // --- Lệnh Chuyển Chế Độ ---
    if (cmd == 'F') { // 'A' = Chuyển sang Tự động (Autonomous)
      isManualMode = false;
      dungXe();
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Che do: Tu Dong");
      isMovingForward = false; // Reset biến LCD của chế độ tự động
    } 
    else if (cmd == 'D') { // 'M' = Chuyển sang Thủ công (Manual)
      isManualMode = true;
      dungXe();
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Che do: Thu Cong");
    }

    // --- Lệnh Điều Khiển (chỉ chạy khi ở chế độ Thủ công) ---
    if (isManualMode) {
      if (cmd == 'D') { // 'F' = Forward (Tiến)
        tienXe();
        lcd.setCursor(0, 1);
        lcd.print("Thu cong: Tien   ");
      } else if (cmd == 'E') { // 'B' = Backward (Lùi)
        luiXe();
        lcd.setCursor(0, 1);
        lcd.print("Thu cong: Lui    ");
      } else if (cmd == 'B') { // 'L' = Left (Trái)
        reTrai();
        lcd.setCursor(0, 1);
        lcd.print("Thu cong: Trai   ");
      } else if (cmd == 'A') { // 'R' = Right (Phải)
        rePhai();
        lcd.setCursor(0, 1);
        lcd.print("Thu cong: Phai   ");
      } else if (cmd == 'C') { // 'S' = Stop (Dừng)
        dungXe();
        lcd.setCursor(0, 1);
        lcd.print("Thu cong: Dung   ");
      }
    }
  }

  // 2. Chạy chế độ tương ứng
  if (isManualMode) {
    // Ở chế độ thủ công, xe chỉ đứng yên
    // cho đến khi nhận được lệnh (đã xử lý ở trên).
  } else {
    // Nếu không phải thủ công, chạy code tự hành của bạn
    runAutonomousMode();
  }
}

// ==== CHẾ ĐỘ TỰ HÀNH (CODE GỐC CỦA BẠN) ====
void runAutonomousMode() {
  int distance = readDistance(); 

  Serial.print("Distance: ");
  Serial.println(distance);

  if (!isMovingForward) {
      lcd.setCursor(0, 0);
      lcd.print("Che do: Tu Dong ");
  }
  lcd.setCursor(13, 0);
  lcd.print(distance);
  lcd.print(" ");

  if (distance < SAFE_DISTANCE && distance > 0) {
    if (isMovingForward) {
      lcd.setCursor(0, 1);
      lcd.print("Vat can! Dung lai ");
      isMovingForward = false;
    }
    
    dungXe();
    delay(100); 

    luiXe();
    lcd.setCursor(0, 1);
    lcd.print("Lui lai...        ");
    delay(600); 
    dungXe();
    delay(100); 

    int rightDist = checkRight();
    int leftDist = checkLeft();

    Serial.print("Right: ");
    Serial.print(rightDist);
    Serial.print(" | Left: ");
    Serial.println(leftDist);

    if (leftDist > rightDist) {
      reTrai();
      lcd.setCursor(0, 1);
      lcd.print("Re trai...        ");
      delay(800); 
    } else {
      rePhai();
      lcd.setCursor(0, 1);
      lcd.print("Re phai...        ");
      delay(800); 
    }
    dungXe();
    delay(100); 
  } else {
    tienXe();
    if (!isMovingForward) {
      lcd.setCursor(0, 1);
      lcd.print("Di thang...       ");
      isMovingForward = true;
    }
  }

  delay(30); 
}


// ==== HÀM ĐỌC KHOẢNG CÁCH ====
int readDistance() {
  return sonar.ping_cm();
}

// ==== HÀM QUÉT SERVO ====
int checkLeft() {
  servo.write(servoLeft);
  delay(300); 
  int d = readDistance();
  servo.write(servoCenter);
  delay(150); 
  return d;
}

int checkRight() {
  servo.write(servoRight);
  delay(300); 
  int d = readDistance();
  servo.write(servoCenter);
  delay(150); 
  return d;
}

// ==== HÀM ĐIỀU KHIỂN XE ====
void tienXe() {
  analogWrite(ENA, speedMotor);
  analogWrite(ENB, speedMotor);
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, HIGH);
  digitalWrite(IN4, LOW);
}

void luiXe() {
  analogWrite(ENA, speedMotor);
  analogWrite(ENB, speedMotor);
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, HIGH);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, HIGH);
}

void reTrai() {
  analogWrite(ENA, turnSpeed);
  analogWrite(ENB, turnSpeed);
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, HIGH);
  digitalWrite(IN3, HIGH);
  digitalWrite(IN4, LOW);
}

void rePhai() {
  analogWrite(ENA, turnSpeed);
  analogWrite(ENB, turnSpeed);
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, HIGH);
}

void dungXe() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, LOW);
}
