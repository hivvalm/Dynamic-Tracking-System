#include <Servo.h>

Servo panServo;
Servo tiltServo;

// Use PWM capable pins on the Mega
const int PAN_PIN = 9;
const int TILT_PIN = 10;

void setup() {
  // Must match the baud rate in your Qt SerialManager exactly!
  Serial.begin(115200);
  
  // Set a very short timeout (default is 1000ms) so the loop never hangs
  Serial.setTimeout(10); 
  
  panServo.attach(PAN_PIN);
  tiltServo.attach(TILT_PIN);
  
  // Initialize gimbal to center
  panServo.write(90);
  tiltServo.write(90);
}

void loop() {
  // Check if Qt has sent a full packet ending in a newline
  if (Serial.available() > 0) {
    
    // Read the packet instantly up to the newline character
    String packet = Serial.readStringUntil('\n');
    packet.trim(); // Strip invisible carriage returns (\r) or spaces
    
    // Safety check to ignore empty packets
    if (packet.length() == 0) return;

    // -----------------------------------------------------
    // PARSE PAN ( format "S1:90")
    // -----------------------------------------------------
    if (packet.startsWith("S1:")) {
      // Cut off the "S1:" part to isolate the number
      String valueStr = packet.substring(3); 
      int angle = valueStr.toInt();
      
      // Hardware-level safety clamp
      angle = constrain(angle, 0, 180);
      panServo.write(angle);
    }
    
    // -----------------------------------------------------
    // PARSE TILT ( format "S2:90")
    // -----------------------------------------------------
    else if (packet.startsWith("S2:")) {
      String valueStr = packet.substring(3);
      int angle = valueStr.toInt();
      
      angle = constrain(angle, 0, 180);
      tiltServo.write(angle);
    }
  }
}