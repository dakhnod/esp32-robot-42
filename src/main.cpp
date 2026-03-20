#include <Arduino.h>
#include <FastAccelStepper.h>
#include <driver/gpio.h>
#include <WiFi.h>
#include <AsyncMqttClient.h>
#include <cJSON.h>
#include <freertos/task.h>
#include <freertos/queue.h>

#define GPIO_OUTPUT_ENABLE     0
#define GPIO_OUTPUT_LEFT_STEP  1
#define GPIO_OUTPUT_LEFT_DIR   2
#define GPIO_OUTPUT_RIGHT_STEP 3
#define GPIO_OUTPUT_RIGHT_DIR  4

FastAccelStepperEngine engine;
FastAccelStepper *steppers[2];

IPAddress mqttServer(192, 168, 0, 107);
AsyncMqttClient mqttClient;

int leftPos = 0, rightPos = 0;

void onMessage(char* topic, char* payload, AsyncMqttClientMessageProperties properties, size_t len, size_t index, size_t total);

QueueHandle_t stepperQueues[2];

void stepperTask(void *params) {
    while(true) {
        int steps;
        xQueueReceive(stepperQueues[(int)params], &steps, 99999999);

        Serial.printf("Stepper %d moving %d steps\n", (int)params, steps);

        steppers[(int)params]->move(steps, true);
    }
}

void setup() {
    Serial.begin(0);

    stepperQueues[0] = xQueueCreate(16, sizeof(int));
    stepperQueues[1] = xQueueCreate(16, sizeof(int));

    xTaskCreate(stepperTask, "left stepper task", 16000, (void*) 0, tskIDLE_PRIORITY, NULL);
    xTaskCreate(stepperTask, "right stepper task", 16000, (void*) 1, tskIDLE_PRIORITY, NULL);

    mqttClient.setServer(mqttServer, 1883);
    mqttClient.onConnect([](bool sessionPresent){
        Serial.println("MQTT connected");
        digitalWrite(8, 1);

        mqttClient.subscribe("stepper", 2);
    });

    mqttClient.onDisconnect([](AsyncMqttClientDisconnectReason reason){
        Serial.printf("MQTT disconnected %d\n", reason);
    });

    mqttClient.onMessage(onMessage);

    // WiFi.begin("BillWiTheScienceFi", "uhpidNEYh9PgRPUbFDFf");
    WiFi.begin("DoubleD", "DoubleD3141");

    WiFi.onEvent([](arduino_event_id_t event){
        if(event == ARDUINO_EVENT_WIFI_STA_GOT_IP) {
            Serial.println("connecting to mqtt...");
            mqttClient.connect();
        }
    });


    gpio_config_t config = {
        .pin_bit_mask = 0b11111,
        .mode = GPIO_MODE_OUTPUT
    };
    gpio_config(&config);
    pinMode(8, OUTPUT);

    engine.init();

    steppers[0] = engine.stepperConnectToPin(GPIO_OUTPUT_LEFT_STEP);
    steppers[0]->setAcceleration(4000);
    steppers[0]->setDirectionPin(GPIO_OUTPUT_LEFT_DIR);
    steppers[0]->setSpeedInHz(2000);
    // leftStepper->setAutoEnable(true);

    steppers[1] = engine.stepperConnectToPin(GPIO_OUTPUT_RIGHT_STEP);
    steppers[1]->setAcceleration(4000);
    steppers[1]->setDirectionPin(GPIO_OUTPUT_RIGHT_DIR);
    steppers[1]->setSpeedInHz(2000);
    steppers[1]->setEnablePin(GPIO_OUTPUT_ENABLE);
    steppers[1]->setAutoEnable(true);
}

void onMessage(char* topic, char* payload, AsyncMqttClientMessageProperties properties, size_t len, size_t index, size_t total) {
    cJSON *steps, *step, *root, *stepCount;
    int length, stepCountInt;

    Serial.println("message");

    root = cJSON_ParseWithLength(payload, len);
    if(!root) {
        goto end;
    }

    Serial.println("message2");


    steps = cJSON_GetObjectItem(root, "sequence");
    if(!steps) {
        goto end;
    }

    Serial.println("message3");


    length = cJSON_GetArraySize(steps);
    for(int i = 0; i < length; i++) {
        step = cJSON_GetArrayItem(steps, i);
        stepCount = cJSON_GetObjectItem(step, "left");
        if(stepCount) {
            stepCountInt = cJSON_GetNumberValue(stepCount);
            xQueueSend(stepperQueues[0], &stepCountInt, 0);
        }
        stepCount = cJSON_GetObjectItem(step, "right");
        if(stepCount) {
            stepCountInt = cJSON_GetNumberValue(stepCount);
            xQueueSend(stepperQueues[1], &stepCountInt, 0);
        }
    }

end:
    cJSON_free(root);
}

void loop() {
    // mqttClient.loop();
}