//speech to text -large language modal -text to speech 
/* 
   main board:esp32 s3 series 
   amplifier:MAX98357
   microphone:INMP441
   touch:TTP223
   (on opsram)

    */


#include <WiFi.h>
#include <HTTPClient.h>
#include "driver/i2s.h"
#include "base64.h"
#include <math.h>

// ===== WiFi credentials =====
const char* ssid = "wifi_ssid";  // change this 
const char* password = "password"; //change this 

// ===== API keys =====
const char* GOOGLE_API_KEY_STT = "speech_to_text_api"; //google speech to text api (google cloud api)
const char* GOOGLE_API_KEY_TTS = "text_to_speech_api"; //google text to speech api (google cloud api)
const char* GEMINI_API_KEY = "gemini_api"; //gemini api (google ai studio)

// ===== I2S MIC (INMP441) =====
#define I2S_WS   1
#define I2S_SD   2
#define I2S_SCK  3
#define SAMPLE_RATE      16000
#define RECORD_TIME_SEC 5 // change record time
#define BUFFER_SIZE      (SAMPLE_RATE * RECORD_TIME_SEC)
int16_t buffer[BUFFER_SIZE];

// ===== I2S AUDIO OUT (MAX98357) =====
#define I2S_BCLK_OUT 4
#define I2S_LRCLK_OUT 5
#define I2S_DOUT_OUT 6

// ===== TTP223 Touch Sensor ( TTP223) =====
#define TTP223_PIN 7

// Function Prototypes
void setupI2S_MIC();
void recordAudio();
String sendToGoogleSpeech(String base64Audio);
String getGeminiReply(String prompt);
void playTTS(String text);
void playAudioFromBuffer(const uint8_t* data, size_t len);
void runVoiceAssistant(); 


// ======== SETUP ========
void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n ESP32S3 Voice Assistant Booting...");

  // WiFi setup
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(500);
  }
  Serial.println("\n WiFi Connected!");

  pinMode(TTP223_PIN, INPUT);
  Serial.println("TTP223 Touch Sensor Ready .");
  Serial.println("Waiting for touch to start recording...");
}


// ======== MAIN LOOP ========
void loop() {
  
  if (digitalRead(TTP223_PIN) == HIGH) {
    delay(50); 
    if (digitalRead(TTP223_PIN) == HIGH) {
      Serial.println("\n Touch Detected! Starting Voice Assistant...");
      while (digitalRead(TTP223_PIN) == HIGH) {
        delay(10);
      }
      runVoiceAssistant();
    }
  }
  delay(100);
}


// ======== VOICE ASSISTANT LOGIC FUNCTION  ========
void runVoiceAssistant() {
  // Start recording
  setupI2S_MIC();
  Serial.println("🎙 Recording voice for 5 seconds...");
  recordAudio();

  Serial.println(" Encoding audio...");
  String base64Audio = base64::encode((uint8_t*)buffer, sizeof(buffer));

  Serial.println(" Sending to Google Speech API...");
  String userText = sendToGoogleSpeech(base64Audio);

  if (userText == "") {
    Serial.println(" No speech recognized.");
    return;
  }

  Serial.println(" You said: " + userText);
  Serial.println(" Sending to Gemini AI...");

  String aiReply = getGeminiReply(userText);
  Serial.println(" Gemini: " + aiReply);

  Serial.println(" Speaking reply...");
  playTTS(aiReply);
  
  Serial.println("\n Waiting for next touch...");
}


// ======== MICROPHONE FUNCTIONS========
void setupI2S_MIC() {
  i2s_config_t i2s_config = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
    .sample_rate = SAMPLE_RATE,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
    .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
    .communication_format = I2S_COMM_FORMAT_I2S,
    .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count = 8,
    .dma_buf_len = 256,
    .use_apll = false
  };

  i2s_pin_config_t pin_config = {
    .bck_io_num = I2S_SCK,
    .ws_io_num = I2S_WS,
    .data_out_num = I2S_PIN_NO_CHANGE,
    .data_in_num = I2S_SD
  };

  i2s_driver_install(I2S_NUM_0, &i2s_config, 0, NULL);
  i2s_set_pin(I2S_NUM_0, &pin_config);
  i2s_start(I2S_NUM_0);
}

void recordAudio() {
  size_t bytesRead;
  i2s_read(I2S_NUM_0, (char*)buffer, sizeof(buffer), &bytesRead, portMAX_DELAY);
  i2s_stop(I2S_NUM_0);
  i2s_driver_uninstall(I2S_NUM_0);
  Serial.println(" Recording complete!");
}


// ======== GOOGLE SPEECH-TO-TEXT ========
String sendToGoogleSpeech(String base64Audio) {
  HTTPClient http;
  String url = "https://speech.googleapis.com/v1/speech:recognize?key=" + String(GOOGLE_API_KEY_STT);
  http.begin(url);
  http.addHeader("Content-Type", "application/json");

  String jsonData = "{\"config\":{\"encoding\":\"LINEAR16\",\"sampleRateHertz\":16000,"
                    "\"languageCode\":\"en-IN\"},\"audio\":{\"content\":\"" + base64Audio + "\"}}";

  int httpCode = http.POST(jsonData);
  if (httpCode > 0) {
    String payload = http.getString();
    int start = payload.indexOf("\"transcript\": \"");
    if (start != -1) {
      start += 15;
      int end = payload.indexOf("\"", start);
      String transcript = payload.substring(start, end);
      http.end();
      return transcript;
    }
  }
  http.end();
  return "";
}


// ======== GEMINI AI ========
String getGeminiReply(String prompt) {
  HTTPClient http;
  String url = "https://generativelanguage.googleapis.com/v1/models/gemini-2.5-flash:generateContent?key=" + String(GEMINI_API_KEY);
  http.begin(url);
  http.addHeader("Content-Type", "application/json");

  String jsonBody = "{\"contents\":[{\"parts\":[{\"text\":\"" + prompt + "\"}]}]}";
  int httpCode = http.POST(jsonBody);
  if (httpCode > 0) {
    String payload = http.getString();
    int start = payload.indexOf("\"text\": \"");
    if (start != -1) {
      start += 9;
      int end = payload.indexOf("\"", start);
      String reply = payload.substring(start, end);
      http.end();
      return reply;
    }
  }
  http.end();
  return "I couldn't process that.";
}


// ======== GOOGLE TEXT-TO-SPEECH========
void playTTS(String text) {
  if (WiFi.status() != WL_CONNECTED) return;
  HTTPClient http;
  String ttsURL = "https://texttospeech.googleapis.com/v1/text:synthesize?key=" + String(GOOGLE_API_KEY_TTS);
  http.begin(ttsURL);
  http.addHeader("Content-Type", "application/json");

  String body = "{\"input\":{\"text\":\"" + text +
                "\"},\"voice\":{\"languageCode\":\"en-IN\",\"name\":\"en-IN-Wavenet-C\"},"
                "\"audioConfig\":{\"audioEncoding\":\"LINEAR16\"}}";

  int httpCode = http.POST(body);
  if (httpCode > 0) {
    String response = http.getString();
    int start = response.indexOf("\"audioContent\": \"") + 17;
    int end = response.indexOf("\"", start);
    String base64Audio = response.substring(start, end);

    String decodedAudio = "";
    int val = 0, valb = -8;
    for (int i = 0; i < base64Audio.length(); i++) {
      unsigned char c = base64Audio[i];
      int d = (c >= 'A' && c <= 'Z') ? c - 'A' :
              (c >= 'a' && c <= 'z') ? c - 'a' + 26 :
              (c >= '0' && c <= '9') ? c - '0' + 52 :
              (c == '+') ? 62 : (c == '/') ? 63 : -1;
      if (d == -1) continue;
      val = (val << 6) + d;
      valb += 6;
      if (valb >= 0) {
        decodedAudio += char((val >> valb) & 0xFF);
        valb -= 8;
      }
    }

    Serial.printf("Decoded audio size: %d bytes\n", decodedAudio.length());
    playAudioFromBuffer((const uint8_t*)decodedAudio.c_str(), decodedAudio.length());
  } else {
    Serial.printf(" TTS HTTP error: %s\n", http.errorToString(httpCode).c_str());
  }
  http.end();
}


// ======== I2S PLAYBACK (MAX98357)  ========
void playAudioFromBuffer(const uint8_t* data, size_t len) {
  Serial.println(" Playing audio through MAX98357...");

  i2s_config_t i2s_config = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX),
    .sample_rate = 16000,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
    .channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT,
    .communication_format = I2S_COMM_FORMAT_I2S,
    .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count = 8,
    .dma_buf_len = 512,
    .use_apll = false
  };

  i2s_pin_config_t pin_config = {
    .bck_io_num = I2S_BCLK_OUT,
    .ws_io_num = I2S_LRCLK_OUT,
    .data_out_num = I2S_DOUT_OUT,
    .data_in_num = I2S_PIN_NO_CHANGE
  };

  i2s_driver_install(I2S_NUM_1, &i2s_config, 0, NULL);
  i2s_set_pin(I2S_NUM_1, &pin_config);
  i2s_set_clk(I2S_NUM_1, 16000, I2S_BITS_PER_SAMPLE_16BIT, I2S_CHANNEL_STEREO);

  size_t bytes_written;
  i2s_write(I2S_NUM_1, data, len, &bytes_written, portMAX_DELAY);
  i2s_zero_dma_buffer(I2S_NUM_1);
  i2s_driver_uninstall(I2S_NUM_1);

  Serial.printf(" Audio played successfully (%d bytes)\n", bytes_written);
}

// by amalesh_chandhu