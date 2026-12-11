#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <Firebase_ESP_Client.h>
#include <Servo.h>

// ==========================================
// WIFI AND FIREBASE
// ==========================================

// Wifi details
#define WIFI_SSID "skolans wifi"
#define WIFI_PASSWORD "skolans lösenord"

// Firebase project API Key and RTDB URL
#define API_KEY "jag får inte säga"

#define DATABASE_URL "Nuh-uh"


// ==========================================
// MOTOR PINS
// ==========================================

#define MOTOR_A1 5   // D1 = GPIO5
#define MOTOR_A2 0   // D3 = GPIO0


// ==========================================
// SERVO PINS
// ==========================================

const int servoPin = D5;
//IMPORTANT: change it to D6 instead. D8 is not safe
const int secondServoPin = D8;


// ==========================================
// FIREBASE OBJECTS
// ==========================================

FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;


// ==========================================
// SERVO OBJECTS
// ==========================================

Servo myServo;
Servo secondServo;


// ==========================================
// MAIN SERVO CALIBRATION
// ==========================================

// Continuous rotation servo signals

const int STOP_SIGNAL = 1500;
const int FORWARD_SIGNAL = 1700;
const int REVERSE_SIGNAL = 1300;

// Calibrate this value!

const float TIME_PER_REVOLUTION = 2400.0;

// Physical home position

const int HOME_POSITION = 90;

// Calibrated positions for each bucket

const int bucketPositions[] = {
    20,    // Bucket 0
    90,    // Bucket 1 (HOME)
    170,   // Bucket 2
    210,   // Bucket 3
    250,   // Bucket 4
    300    // Bucket 5
};

const int NUMBER_OF_BUCKETS = 6;

// Estimated current main servo position

float currentPosition = HOME_POSITION;


// ==========================================
// SECOND SERVO / CHAMBER
// ==========================================

const int CHAMBER_OPEN = 10;
const int CHAMBER_CLOSED = 160;

const unsigned long CHAMBER_OPEN_TIME = 1000;


// ==========================================
// TIMING BETWEEN ACTIONS
// ==========================================

// Time to wait after the feeding motor stops

const unsigned long WAIT_AFTER_MOTOR_STOP_MS = 1000;

// Time to wait after the main servo reaches a bucket,
// before opening the chamber

const unsigned long WAIT_BEFORE_CHAMBER_OPEN = 1000;

// Time to wait after closing the chamber,
// before returning the main servo home

const unsigned long WAIT_AFTER_CHAMBER_CLOSE = 1000;

// Time to wait after the main servo reaches home

const unsigned long WAIT_AFTER_RETURN_HOME = 1000;

// Time to wait before starting the feeding motor

const unsigned long WAIT_BEFORE_MOTOR_START = 1500;


// ==========================================
// MOTOR SETTINGS
// ==========================================

int motorSpeed = 500;

bool motorOn = false;
bool motorPulseState = false;

unsigned long lastMotorToggle = 0;

const unsigned long MOTOR_ON_TIME = 500;
const unsigned long MOTOR_OFF_TIME = 500;

// Safety timeout for feeding

const unsigned long MAX_FEEDING_TIME = 30000;

unsigned long feedingStartTime = 0;


// ==========================================
// FIREBASE POLLING
// ==========================================

unsigned long lastFirebaseCheck = 0;

const unsigned long FIREBASE_CHECK_INTERVAL = 500;

// Firebase values

bool startWholeThing = false;
bool newDetection = false;
bool bucketIsDecided = false;

int bucketIndex = 1;


// ==========================================
// MAIN SERVO MOVEMENT
// ==========================================

bool servoMoving = false;

unsigned long servoMoveStart = 0;
unsigned long servoMoveDuration = 0;

int servoTargetPosition = HOME_POSITION;


// ==========================================
// SYSTEM STATES
// ==========================================

enum SystemState {

    IDLE,

    FEEDING,

    WAIT_AFTER_MOTOR_STOP,

    WAIT_FOR_BUCKET,

    MOVE_TO_BUCKET,

    WAIT_BEFORE_OPEN,

    OPEN_CHAMBER,

    WAIT_AFTER_CLOSE,

    RETURN_HOME,

    WAIT_AFTER_HOME,

    WAIT_BEFORE_FEEDING,

    ABORT_HOME
};

SystemState systemState = IDLE;

// Timer used for the different waiting states

unsigned long stateTimer = 0;


// ==========================================
// HELPER: STOP MAIN SERVO
// ==========================================

void stopServo() {

    myServo.writeMicroseconds(STOP_SIGNAL);

    servoMoving = false;
}


// ==========================================
// HELPER: START MAIN SERVO MOVEMENT
// ==========================================

void rotateToAngle(int targetAngle) {

    if (targetAngle < 0 || targetAngle > 360) {

        Serial.println("Invalid servo angle!");
        return;
    }

    float difference = targetAngle - currentPosition;

    if (abs(difference) < 1) {

        stopServo();

        currentPosition = targetAngle;

        return;
    }

    servoTargetPosition = targetAngle;

    servoMoveDuration =
        (unsigned long)(
            TIME_PER_REVOLUTION *
            abs(difference) / 360.0
        );

    servoMoveStart = millis();

    servoMoving = true;

    if (difference > 0) {

        myServo.writeMicroseconds(FORWARD_SIGNAL);

        Serial.println("Main servo rotating forward...");

    } else {

        myServo.writeMicroseconds(REVERSE_SIGNAL);

        Serial.println("Main servo rotating backward...");
    }
}


// ==========================================
// HELPER: UPDATE SERVO MOVEMENT
// ==========================================

void updateServoMovement() {

    if (!servoMoving) {
        return;
    }

    if (millis() - servoMoveStart >= servoMoveDuration) {

        stopServo();

        currentPosition = servoTargetPosition;

        Serial.print("Main servo reached: ");
        Serial.println(currentPosition);
    }
}


// ==========================================
// MOTOR CONTROL
// ==========================================

void moveMotor(bool on) {

    if (on) {

        analogWrite(MOTOR_A1, motorSpeed);
        digitalWrite(MOTOR_A2, LOW);

    } else {

        analogWrite(MOTOR_A1, 0);
        digitalWrite(MOTOR_A2, LOW);
    }
}


// ==========================================
// MOTOR PULSATION
// ==========================================

void controlMotor() {

    if (!motorOn) {

        moveMotor(false);

        motorPulseState = false;

        return;
    }

    unsigned long currentMillis = millis();

    unsigned long interval = motorPulseState
        ? MOTOR_ON_TIME
        : MOTOR_OFF_TIME;

    if (currentMillis - lastMotorToggle >= interval) {

        lastMotorToggle = currentMillis;

        motorPulseState = !motorPulseState;

        moveMotor(motorPulseState);
    }
}


// ==========================================
// START MOTOR PULSATION
// ==========================================

void startMotor() {

    motorOn = true;

    motorPulseState = true;

    lastMotorToggle = millis();

    moveMotor(true);

    Serial.println("Motor pulsation STARTED");
}


// ==========================================
// STOP MOTOR
// ==========================================

void stopMotor() {

    motorOn = false;

    motorPulseState = false;

    moveMotor(false);

    Serial.println("Motor STOPPED");
}


// ==========================================
// READ FIREBASE VALUES
// ==========================================

void readFirebaseValues() {

    // Read start_the_whole_thing

    if (Firebase.RTDB.getBool(
        &fbdo, "/start_the_whole_thing")) {

        startWholeThing = fbdo.boolData();

    } else {

        Serial.print("Start read failed: ");
        Serial.println(fbdo.errorReason());
    }

    // Read new_detection

    if (Firebase.RTDB.getBool(
        &fbdo, "/new_detection")) {

        newDetection = fbdo.boolData();

    } else {

        Serial.print("Detection read failed: ");
        Serial.println(fbdo.errorReason());
    }

    // Read bucket_is_decided

    if (Firebase.RTDB.getBool(
        &fbdo, "/bucket_is_decided")) {

        bucketIsDecided = fbdo.boolData();

    } else {

        Serial.print("Bucket decision read failed: ");
        Serial.println(fbdo.errorReason());
    }
}


// ==========================================
// RESET FIREBASE VALUES AFTER SORTING
// ==========================================

void resetFirebaseValues() {

    Serial.println("Resetting Firebase values...");

    // Reset bucket index to 1 (HOME)

    if (!Firebase.RTDB.setInt(
        &fbdo, "/bucket_index", 1)) {

        Serial.println(fbdo.errorReason());
    }

    // Reset bucket decision

    if (!Firebase.RTDB.setBool(
        &fbdo, "/bucket_is_decided", false)) {

        Serial.println(fbdo.errorReason());
    }

    // Reset detection

    if (!Firebase.RTDB.setBool(
        &fbdo, "/new_detection", false)) {

        Serial.println(fbdo.errorReason());
    }

    // Update local values

    bucketIndex = 1;

    bucketIsDecided = false;

    newDetection = false;

    Serial.println("Firebase reset complete.");
}


// ==========================================
// SET CHAMBER POSITION
// ==========================================

void setChamber(int angle) {

    secondServo.write(angle);

    // Keep Firebase synchronized

    if (!Firebase.RTDB.setInt(
        &fbdo, "/secondServoDegree", angle)) {

        Serial.print("Chamber Firebase write failed: ");
        Serial.println(fbdo.errorReason());
    }

    Serial.print("Chamber position: ");
    Serial.println(angle);
}


// ==========================================
// HANDLE SYSTEM START
// ==========================================

void startSystem() {

    Serial.println("================================");
    Serial.println("SYSTEM STARTED");
    Serial.println("================================");

    // Wait before starting the feeding motor

    stateTimer = millis();

    systemState = WAIT_BEFORE_FEEDING;
}


// ==========================================
// HANDLE NEW DETECTION
// ==========================================

void handleNewDetection() {

    Serial.println("NEW LEGO DETECTION!");

    // Immediately stop feeding

    stopMotor();

    // Start waiting timer

    stateTimer = millis();

    systemState = WAIT_AFTER_MOTOR_STOP;
}


// ==========================================
// HANDLE BUCKET DECISION
// ==========================================

void handleBucketDecision() {

    Serial.println("Bucket decision received!");

    // Read bucket index from Firebase

    if (!Firebase.RTDB.getInt(
        &fbdo, "/bucket_index")) {

        Serial.print("Bucket index read failed: ");
        Serial.println(fbdo.errorReason());

        return;
    }

    bucketIndex = fbdo.intData();

    Serial.print("Selected bucket: ");
    Serial.println(bucketIndex);

    // Validate bucket index

    if (bucketIndex < 0 ||
        bucketIndex >= NUMBER_OF_BUCKETS) {

        Serial.println("INVALID BUCKET INDEX!");

        // Wait for a valid decision

        return;
    }

    // Move main servo to selected bucket

    rotateToAngle(bucketPositions[bucketIndex]);

    systemState = MOVE_TO_BUCKET;
}


// ==========================================
// HANDLE SORTING PROCESS
// ==========================================

void handleSorting() {

    switch (systemState) {

        // ----------------------------------
        // IDLE
        // ----------------------------------

        case IDLE:

            stopMotor();

            break;


        // ----------------------------------
        // FEEDING
        // ----------------------------------

        case FEEDING:

            // Safety timeout

            if (millis() - feedingStartTime >=
                MAX_FEEDING_TIME) {

                stopMotor();

                Serial.println(
                    "FEEDING TIMEOUT! Motor stopped."
                );
            }

            // New LEGO piece detected

            if (newDetection) {

                handleNewDetection();
            }

            break;


        // ----------------------------------
        // WAIT AFTER MOTOR STOP
        // ----------------------------------

        case WAIT_AFTER_MOTOR_STOP:

            if (millis() - stateTimer >=
                WAIT_AFTER_MOTOR_STOP_MS) {

                Serial.println(
                    "Waiting for bucket decision..."
                );

                systemState = WAIT_FOR_BUCKET;
            }

            break;


        // ----------------------------------
        // WAIT FOR BUCKET DECISION
        // ----------------------------------

        case WAIT_FOR_BUCKET:

            stopMotor();

            if (bucketIsDecided) {

                handleBucketDecision();
            }

            break;


        // ----------------------------------
        // MOVE MAIN SERVO TO BUCKET
        // ----------------------------------

        case MOVE_TO_BUCKET:

            if (!servoMoving) {

                Serial.println(
                    "Main servo reached bucket."
                );

                // Start waiting before opening chamber

                stateTimer = millis();

                systemState = WAIT_BEFORE_OPEN;
            }

            break;


        // ----------------------------------
        // WAIT BEFORE OPENING CHAMBER
        // ----------------------------------

        case WAIT_BEFORE_OPEN:

            if (millis() - stateTimer >=
                WAIT_BEFORE_CHAMBER_OPEN) {

                Serial.println("Opening chamber...");

                setChamber(CHAMBER_OPEN);

                stateTimer = millis();

                systemState = OPEN_CHAMBER;
            }

            break;


        // ----------------------------------
        // CHAMBER OPEN
        // ----------------------------------

        case OPEN_CHAMBER:

            if (millis() - stateTimer >=
                CHAMBER_OPEN_TIME) {

                Serial.println("Closing chamber...");

                setChamber(CHAMBER_CLOSED);

                stateTimer = millis();

                systemState = WAIT_AFTER_CLOSE;
            }

            break;


        // ----------------------------------
        // WAIT AFTER CLOSING CHAMBER
        // ----------------------------------

        case WAIT_AFTER_CLOSE:

            if (millis() - stateTimer >=
                WAIT_AFTER_CHAMBER_CLOSE) {

                Serial.println(
                    "Returning main servo home..."
                );

                rotateToAngle(HOME_POSITION);

                systemState = RETURN_HOME;
            }

            break;


        // ----------------------------------
        // RETURN MAIN SERVO HOME
        // ----------------------------------

        case RETURN_HOME:

            if (!servoMoving) {

                Serial.println(
                    "Main servo reached HOME."
                );

                stateTimer = millis();

                systemState = WAIT_AFTER_HOME;
            }

            break;


        // ----------------------------------
        // WAIT AFTER RETURNING HOME
        // ----------------------------------

        case WAIT_AFTER_HOME:

            if (millis() - stateTimer >=
                WAIT_AFTER_RETURN_HOME) {

                Serial.println("Resetting Firebase...");

                resetFirebaseValues();

                stateTimer = millis();

                systemState = WAIT_BEFORE_FEEDING;
            }

            break;


        // ----------------------------------
        // WAIT BEFORE STARTING FEEDING
        // ----------------------------------

        case WAIT_BEFORE_FEEDING:

            if (millis() - stateTimer >=
                WAIT_BEFORE_MOTOR_START) {

                Serial.println(
                    "Starting next feeding cycle..."
                );

                feedingStartTime = millis();

                startMotor();

                systemState = FEEDING;
            }

            break;


        // ----------------------------------
        // ABORT AND RETURN HOME
        // ----------------------------------

        case ABORT_HOME:

            stopMotor();

            if (!servoMoving) {

                Serial.println(
                    "System returned to idle."
                );

                systemState = IDLE;
            }

            break;
    }
}


// ==========================================
// HANDLE SYSTEM STOP
// ==========================================

void handleSystemStop() {

    if (systemState == IDLE ||
        systemState == ABORT_HOME) {

        return;
    }

    Serial.println("SYSTEM STOP REQUESTED!");

    // Stop motor immediately

    stopMotor();

    // Close chamber

    setChamber(CHAMBER_CLOSED);

    // Stop any current servo movement

    stopServo();

    // Return main servo to home

    if (abs(currentPosition - HOME_POSITION) >= 1) {

        rotateToAngle(HOME_POSITION);

        systemState = ABORT_HOME;

    } else {

        systemState = IDLE;

        Serial.println("System is IDLE.");
    }
}


// ==========================================
// SETUP
// ==========================================

void setup() {

    Serial.begin(115200);

    delay(1000);

    // Motor initialization

    pinMode(MOTOR_A1, OUTPUT);
    pinMode(MOTOR_A2, OUTPUT);

    analogWriteRange(1023);
    analogWriteFreq(1000);

    moveMotor(false);

    // Connect Wi-Fi

    Serial.println("Connecting to WiFi...");

    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    while (WiFi.status() != WL_CONNECTED) {

        delay(500);

        Serial.print(".");
    }

    Serial.println("\nWiFi connected!");

    // Configure Firebase

    config.api_key = API_KEY;

    config.database_url = DATABASE_URL;

    Firebase.reconnectNetwork(true);

    fbdo.setBSSLBufferSize(4096, 1024);

    // Anonymous authentication

    Serial.println("Signing in to Firebase...");

    if (Firebase.signUp(&config, &auth, "", "")) {

        Serial.println(
            "Firebase authentication successful!"
        );

    } else {

        Serial.println(
            config.signer.signupError.message.c_str()
        );

        return;
    }

    Firebase.begin(&config, &auth);

    Serial.println("Waiting for Firebase...");

    while (!Firebase.ready()) {

        delay(100);
    }

    Serial.println("Firebase connected!");

    // Initialize main servo

    myServo.attach(servoPin);

    stopServo();

    currentPosition = HOME_POSITION;

    Serial.println(
        "Main servo initialized at 90 degrees."
    );

    // Initialize chamber servo

    secondServo.attach(secondServoPin);

    secondServo.write(CHAMBER_CLOSED);

    Serial.println("Chamber initialized and closed.");

    // Initialize system

    stopMotor();

    systemState = IDLE;

    Serial.println("================================");
    Serial.println("SORTING SYSTEM READY");
    Serial.println("Waiting for start command...");
    Serial.println("================================");
}


// ==========================================
// MAIN LOOP
// ==========================================

void loop() {

    // Always update servo and motor

    controlMotor();

    updateServoMovement();

    // Firebase communication

    if (Firebase.ready()) {

        if (millis() - lastFirebaseCheck >=
            FIREBASE_CHECK_INTERVAL) {

            lastFirebaseCheck = millis();

            readFirebaseValues();
        }
    }

    // ----------------------------------
    // CHECK START / STOP COMMAND
    // ----------------------------------

    if (!startWholeThing) {

        handleSystemStop();

    } else {

        // ----------------------------------
        // START SYSTEM IF IDLE
        // ----------------------------------

        if (systemState == IDLE) {

            startSystem();
        }

        // ----------------------------------
        // HANDLE SORTING PROCESS
        // ----------------------------------

        handleSorting();
    }

    // ----------------------------------
    // MOTOR SAFETY
    // ----------------------------------

    if (!startWholeThing) {

        stopMotor();
    }
}
