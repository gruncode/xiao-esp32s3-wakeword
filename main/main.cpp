#include <driver/i2s_pdm.h>
#include <driver/i2s_std.h>
#include <stdio.h>

#include "esphome/components/i2s_audio/microphone/i2s_audio_microphone.h"
#include "esphome/components/micro_wake_word/micro_wake_word.h"

// tflite model - Pre-trained "Alexa" model (professionally trained!)
#include "alexa.h"

// XIAO ESP32-S3 Sense PDM Microphone
#define I2S_PDM_CLK_PIN GPIO_NUM_42  // PDM Clock
#define I2S_PDM_DATA_PIN GPIO_NUM_41 // PDM Data
#define I2S_PORT I2S_NUM_0
#define SAMPLE_RATE_HZ 16000  // 16kHz for wake word detection

bool gDetected = false;

void wakeWordDetected(std::string detected_wake_word);
void wakeWordDetectionTask(void *params);

void wakeWordDetected(std::string detected_wake_word) {
    gDetected = true;
    printf("\nWake word callback: %s detected!\n", detected_wake_word.c_str());
}

void wakeWordDetectionTask(void *params) {
    esphome::i2s_audio::I2SAudioMicrophone microphone;
    esphome::micro_wake_word::MicroWakeWord wakeWord;

    uint8_t *model = const_cast<uint8_t *>(alexa_tflite);

    printf("Initializing microWakeWord for XIAO ESP32-S3...\n");
    printf("Using PRE-TRAINED 'Alexa' model (professionally trained!)\n");

    // ============== PDM MICROPHONE CONFIGURATION ==============
    // The XIAO ESP32-S3 Sense has a PDM (Pulse Density Modulation) microphone
    // PDM microphones only require CLK and DATA pins (no WS/Word Select pin needed)

    // Configure I2S channel settings
    microphone.set_channel(I2S_CHANNEL_DEFAULT_CONFIG(I2S_PORT, I2S_ROLE_MASTER));

    // Set GPIO pins for PDM microphone
    microphone.set_bclk_pin(I2S_PDM_CLK_PIN);     // PDM Clock pin on GPIO42
    microphone.set_din_pin(I2S_PDM_DATA_PIN);     // PDM Data pin on GPIO41

    // Set audio parameters
    microphone.set_sample_rate(SAMPLE_RATE_HZ);                    // 16000 Hz for wake word detection
    microphone.set_bits_per_sample(I2S_DATA_BIT_WIDTH_16BIT);     // 16-bit audio samples (models trained on this!)

    // IMPORTANT: Enable PDM mode (this is the key change!)
    // Without this, the driver tries to use standard I2S mode which requires a WS pin
    microphone.set_pdm_mode(true);

    // Configure wake word detector
    wakeWord.set_microphone(&microphone);

    // Parameters: model, probability_cutoff, sliding_window_size, wake_word_name, tensor_arena_size
    // TESTING: Lowered threshold to 0.5 to see if model responds at all
    wakeWord.add_wake_word_model(model, 0.5f, 5, "Alexa", 22348);
    wakeWord.set_features_step_size(10);  // 10ms feature extraction
    wakeWord.add_detection_callback(&wakeWordDetected);

    printf("Starting wake word detection...\n");

    // Test microphone is actually reading data
    printf("Testing microphone... ");
    microphone.setup();
    microphone.start();
    vTaskDelay(pdMS_TO_TICKS(500));  // Wait 500ms for mic to stabilize

    int16_t test_buffer[128];
    size_t bytes_read = microphone.read(test_buffer, sizeof(test_buffer));
    printf("Read %zu bytes from microphone\n", bytes_read);

    if (bytes_read == 0) {
        printf("⚠️  WARNING: Microphone not reading any data!\n");
        printf("Check hardware connections (GPIO 41/42)\n");
    } else {
        printf("✓ Microphone is working\n");
    }

    wakeWord.setup();
    wakeWord.start();

    printf("✅ Ready! Say 'ALEXA' to trigger detection.\n");
    printf("⚠️  TESTING: Lowered to 50%% threshold to test if model works\n");
    printf("Detection settings: threshold=0.5, window=5\n");
    printf("Speak clearly 0.5-1m from device...\n");
    printf("Pronounce: 'ah-LEX-ah' or try ANY words to see response\n\n");

    // Debug counters
    uint32_t loop_count = 0;
    uint32_t last_debug_time = 0;

    for (;;) {
        wakeWord.loop();
        loop_count++;

        if (gDetected) {
            printf("\n*** WAKE WORD DETECTED! ***\n\n");
            gDetected = false;
            // Restart listening for next detection
            vTaskDelay(pdMS_TO_TICKS(1000));  // Brief pause
            printf("Listening again...\n");
            wakeWord.start();
            loop_count = 0;  // Reset counter
        }

        // Print periodic heartbeat to show system is running (every 5 seconds)
        uint32_t now = xTaskGetTickCount() * portTICK_PERIOD_MS;
        if (now - last_debug_time >= 5000) {
            printf("[Listening... loops=%lu]\n", loop_count);
            last_debug_time = now;
            loop_count = 0;
        }

        vTaskDelay(pdMS_TO_TICKS(10));  // Yield to other tasks
    }
}

extern "C" void app_main(void) {
    printf("=== XIAO ESP32-S3 microWakeWord Demo ===\n");
    printf("Wake word: 'ALEXA' (Pre-trained professional model!)\n");
    printf("Microphone: PDM on GPIO 41 (DATA) and GPIO 42 (CLK)\n");
    printf("Sample rate: 16kHz, 16-bit (matching model training!)\n\n");

    xTaskCreatePinnedToCore(wakeWordDetectionTask, "wake_word_task", 8192, NULL, 5, NULL, 1);
}
