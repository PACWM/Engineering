#include <Arduino.h>

#include <LiquidCrystal_I2C.h>
#include <Wire.h>
#include <cstring>
#include <Preferences.h>
#include <string>

#define BUZZER_PIN 1
#define SERVO_PIN 15
#define SCREEN_SDA 17
#define SCREEN_SCK 16

#define SERVO_FREQ 50
#define SERVO_PREC 12
#define SERVO_CHANNEL 0

LiquidCrystal_I2C lcd(0x27,16,2);
Preferences preferences;

char keys[4][4] = {
  {'1', '2', '3', 'A'},
  {'4', '5', '6', 'B'},
  {'7', '8', '9', 'C'},
  {'*', '0', '#', 'D'} 
};

byte rowPins[4] = {14, 13, 12, 11}; // connect to the row pinouts of the keypad (8,7,6,5) INPUT
byte colPins[4] = {19, 20, 21, 47}; // connect to the column pinouts of the keyp (4,3,2,1) OUTPUT

char keypass[10] = "1234ABCD9";

void get_keypass(){
	String pass_str = preferences.getString("keypass" , "1234ABCD9\0");
	strcpy(keypass,pass_str.c_str());
	keypass[9] = 0; //sicurezza
}

void save_keypass(){
	preferences.putString("keypass" , keypass);
}

void setup() {
	pinMode(BUZZER_PIN , OUTPUT);

	for (int i = 0; i < 4 ; i++){
		pinMode(colPins[i] , OUTPUT);
		pinMode(rowPins[i] , INPUT_PULLDOWN);
	}
	Serial.begin(115200);

	//LCD SETUP
	Wire.begin(SCREEN_SDA,SCREEN_SCK);
	lcd.init();
	lcd.backlight();
	lcd.setCursor(0,0);
	lcd.print("Insert code:");
	lcd.setCursor(0,1);
	lcd.print("_________   ");
	//SERVO SETUP
	ledcAttachChannel(SERVO_PIN,SERVO_FREQ,SERVO_PREC,SERVO_CHANNEL); //da 103 a 512

	//MEMORY SETUP
	preferences.begin("keypass" , false);
	get_keypass();
}

bool get_pressed(uint8_t *out_col, uint8_t *out_row) {
    for (int x = 0; x < 4; x++) {
        uint8_t writePin = colPins[x];
        digitalWrite(writePin, HIGH);

        for (int y = 0; y < 4; y++) {
            uint8_t readPin = rowPins[y];
            
            if (digitalRead(readPin) == HIGH) {
                digitalWrite(writePin, LOW); // Spegne il pin prima di uscire
                
                // Salva i valori nelle celle di memoria puntate dai parametri
                *out_col = writePin;
                *out_row = readPin;
                return true; // Tasto trovato!
            }
        }
        digitalWrite(writePin, LOW);
    }
    return false; // Nessun tasto premuto
}

byte find_element(byte arr[4] , byte target){
	for (byte i = 0; i < 4; i++){
		if(arr[i] == target){
			return i;
		}
	}
	return 0xFF;
}

void add_number(char *code , char number){
	int len = strlen(code);
	if (len < 9){
		code[len] = number;
		code[len + 1] = '\0';
	}
}

bool check_code(char code[10]){
	return strcmp(code,keypass) == 0;
}

void clean_lcd(){
	lcd.setCursor(0,1);
	lcd.print("_________       ");
	lcd.setCursor(0,1);
}

byte confirm(char pass[10]){
	lcd.setCursor(0,1);
	lcd.print("                     ");
	lcd.setCursor(0,0);
	lcd.print("CONFIRM? (1=Y,2=N)");
	lcd.setCursor(0,1);
	lcd.print(pass);

	uint8_t out_col = 0xFF;
	uint8_t out_row = 0xFF;

	bool OK = get_pressed(&out_col,&out_row);
	if (OK == true){
		int x = find_element(colPins,out_col);
		int y = find_element(rowPins,out_row);

		char letter = keys[y][x];
		if(letter == '1'){
			return 0x01;
		} else if(letter == '2'){
			return 0x00;
		}
	}
	return 0xFF;
}

bool edit(){ //setup loop


	static char new_keypass[10] = "\0";

	static int pointer = 0;
	if (pointer == 9)  {
		delay(100);
		byte action = confirm(new_keypass);
		if ( action == 0x01){
		pointer = 0;
		strcpy(keypass,new_keypass);
		save_keypass();
		clean_lcd();
		return true;
		} else if(action == 0x00){
			pointer = 0;
			return true;
		}
	} else {
		lcd.setCursor(0,0);
		lcd.print("Set code :            ");
		clean_lcd();
		Serial.println(keypass);
		Serial.println("EDITING!");
	}


	//logic
	uint8_t out_col = 0xFF;
	uint8_t out_row = 0xFF;
	static bool already_pressed = false;

	bool OK = get_pressed(&out_col,&out_row);

	if (OK == true and already_pressed == false){
		
		int x = find_element(colPins,out_col);
		int y = find_element(rowPins,out_row);
		
		if (x == 0xFF or y == 0xFF){exit(0xFF);} //This is a problem if it happens, but just to be safe...

		already_pressed = true;
		digitalWrite(BUZZER_PIN,HIGH); //buzzer logic

		char letter = keys[y][x];
		if (letter == '#' and pointer >= 0) { //canc
			new_keypass[pointer] = 0;
			pointer --;

			return false;
		}
		if (letter == '*'){ //exit
			return true;
		}

		if (letter == 'A' or letter == 'B' or letter == 'C' or letter == 'D'){return false;}
		new_keypass[pointer] = letter;
		new_keypass[pointer + 1] = 0;

		pointer ++;

	} else if(OK == false) {
		already_pressed = false;
		digitalWrite(BUZZER_PIN,LOW); //buzzer logic
	}

	//finish loop
	lcd.setCursor(0,1);
	lcd.print(new_keypass);
	
	return false;
}

void loop() {
	static char code[10] = "";
	static bool correct = false;
	static bool editing = false;


	if (editing == true){
		if (edit() == true){
			editing = false;
			lcd.setCursor(0,0);
			lcd.print("Insert code :            ");
			correct = false;
		}
		return;
	}

	Serial.println(code);
	Serial.println("Code :");

	delay(100);
	
	//CODE LOGIC

	uint8_t out_col = 0xFF;
	uint8_t out_row = 0xFF;
	static bool already_pressed = false;

	bool OK = get_pressed(&out_col,&out_row);

	if (OK == true and already_pressed == false){
		
		int x = find_element(colPins,out_col);
		int y = find_element(rowPins,out_row);
		
		if (x == 0xFF or y == 0xFF){exit(0xFF);} //This is a problem if it happens, but just to be safe...


		if (correct == false){ //Normal behavior
			char number = keys[y][x];
			if (number == 'A' or number == 'B' or number == 'C' or number == 'D'){return;}
			if (number == '*'){return;}
			if (number == '#'){
				int len = strlen(code);
				len > 0 ? code[len-1] = '\0' : Serial.println(":/");
			}else{
				Serial.println(number);
				add_number(code , number);
			}

		}else{ //With the correct code
			char number = keys[y][x];
			if (number == '#'){
				correct = false; // THIS IS JUST A RESET
				clean_lcd();
				
			} else if (number == '*'){
				editing = true;
				delay(1000);
			}
		}
	
		
		already_pressed = true;
		digitalWrite(BUZZER_PIN,HIGH); //buzzer logic

		if (correct == false) { //lcd handle
			clean_lcd();
			lcd.print(code); 
		}
	

	} else if(OK == false) {
		already_pressed = false;
		digitalWrite(BUZZER_PIN,LOW); //buzzer logic
	}



	if (strlen(code) == 9){ //Code check
		clean_lcd();

		if (check_code(code) == true) { 
			correct = true;
			lcd.print("CODICE CORRETTO!");
			delay(1000);
		} else {
			lcd.print("CODICE SBAGLIATO");
			delay(1000);
			clean_lcd();
		}

		code[0] = '\0';

	}

	//SERVO CONTROLL
	if (correct == true){
		ledcWrite(SERVO_PIN,512);
	} else {
		ledcWrite(SERVO_PIN,103);
	}
}





