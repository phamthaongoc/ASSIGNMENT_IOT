#include "tinyml.h"
#include "task_webserver.h"
#include "global.h"
#include "forecast_model.h"

namespace
{
    tflite::ErrorReporter *error_reporter = nullptr;
    const tflite::Model *model = nullptr;
    tflite::MicroInterpreter *interpreter = nullptr;
    TfLiteTensor *input = nullptr;
    TfLiteTensor *output = nullptr;

    // Tăng arena để tránh lỗi bộ nhớ khi chạy model TFLite
    constexpr int kTensorArenaSize = 32 * 1024;
    uint8_t tensor_arena[kTensorArenaSize];

    constexpr int WINDOW = 24;

    // Phải giống lúc train Colab
    constexpr float TEMP_MIN = 0.0f;
    constexpr float TEMP_MAX = 50.0f;
    constexpr float HUMI_MIN = 0.0f;
    constexpr float HUMI_MAX = 100.0f;

    float tempHistory[WINDOW];
    float humiHistory[WINDOW];
    int historyCount = 0;

    // Model train theo 5 phút/mẫu.
    // Demo để 5 giây/mẫu để đủ 24 mẫu nhanh hơn.
    // Deploy thật thì đổi thành 300000.
    const unsigned long FORECAST_SAMPLE_MS = 5000;

    unsigned long lastForecastSample = 0;
}

float clamp01(float value)
{
    if (!isfinite(value)) return 0.0f;
    if (value < 0.0f) return 0.0f;
    if (value > 1.0f) return 1.0f;
    return value;
}

float normalizeTemp(float temp)
{
    return clamp01((temp - TEMP_MIN) / (TEMP_MAX - TEMP_MIN));
}

float normalizeHumi(float humi)
{
    return clamp01((humi - HUMI_MIN) / (HUMI_MAX - HUMI_MIN));
}

float denormalizeTemp(float value)
{
    value = clamp01(value);
    return value * (TEMP_MAX - TEMP_MIN) + TEMP_MIN;
}

float denormalizeHumi(float value)
{
    value = clamp01(value);
    return value * (HUMI_MAX - HUMI_MIN) + HUMI_MIN;
}

void addForecastHistory(float temp, float humi)
{
    if (!isfinite(temp) || !isfinite(humi)) {
        Serial.println("Invalid sensor value, skip forecast history update");
        return;
    }

    if (historyCount < WINDOW)
    {
        tempHistory[historyCount] = temp;
        humiHistory[historyCount] = humi;
        historyCount++;
        return;
    }

    for (int i = 0; i < WINDOW - 1; i++)
    {
        tempHistory[i] = tempHistory[i + 1];
        humiHistory[i] = humiHistory[i + 1];
    }

    tempHistory[WINDOW - 1] = temp;
    humiHistory[WINDOW - 1] = humi;
}
void updateForecastDecision(float currentTemp, float currentHumi)
{
    const float TEMP_WARNING = 30.0f;
    const float TEMP_DANGER = 35.0f;
    const float TEMP_EXTREME = 40.0f;

    const float HUMI_WARNING = 70.0f;
    const float HUMI_DANGER = 80.0f;
    const float HUMI_EXTREME = 90.0f;

    const float HORIZON_MIN = 60.0f;   // model dự đoán sau 1 giờ
    const float PRE_ACT_MIN = 10.0f;   // muốn bật actuator trước ngưỡng 10 phút

    // 1. Tính xu hướng từ hiện tại đến dự đoán
    float tempRate = (predictedTemp1h - currentTemp) / HORIZON_MIN;
    float humiRate = (predictedHumi1h - currentHumi) / HORIZON_MIN;

    float timeToTempDanger = -1.0f;
    float timeToHumiDanger = -1.0f;

    if (currentTemp >= TEMP_DANGER)
    {
        timeToTempDanger = 0.0f;
    }
    else if (tempRate > 0.0f)
    {
        timeToTempDanger = (TEMP_DANGER - currentTemp) / tempRate;
    }

    if (currentHumi >= HUMI_DANGER)
    {
        timeToHumiDanger = 0.0f;
    }
    else if (humiRate > 0.0f)
    {
        timeToHumiDanger = (HUMI_DANGER - currentHumi) / humiRate;
    }

    // 2. Risk xét cả hiện tại và tương lai
    // Nếu hiện tại đã nóng/ẩm thì không được báo SAFE dù model dự đoán giảm.
    float maxTemp = max(currentTemp, predictedTemp1h);
    float maxHumi = max(currentHumi, predictedHumi1h);

    bool currentExtreme = (currentTemp >= TEMP_EXTREME || currentHumi >= HUMI_EXTREME);
    bool currentDanger  = (currentTemp >= TEMP_DANGER  || currentHumi >= HUMI_DANGER);
    bool currentWarning = (currentTemp >= TEMP_WARNING || currentHumi >= HUMI_WARNING);

    bool futureExtreme = (predictedTemp1h >= TEMP_EXTREME || predictedHumi1h >= HUMI_EXTREME);
    bool futureDanger  = (predictedTemp1h >= TEMP_DANGER  || predictedHumi1h >= HUMI_DANGER);
    bool futureWarning = (predictedTemp1h >= TEMP_WARNING || predictedHumi1h >= HUMI_WARNING);

    // 3. Chọn mức risk cao nhất giữa hiện tại và dự đoán
    if (maxTemp >= TEMP_EXTREME || maxHumi >= HUMI_EXTREME)
    {
        forecastRisk = "EXTREME";
    }
    else if (maxTemp >= TEMP_DANGER || maxHumi >= HUMI_DANGER)
    {
        forecastRisk = "DANGER";
    }
    else if (maxTemp >= TEMP_WARNING || maxHumi >= HUMI_WARNING)
    {
        forecastRisk = "WARNING";
    }
    else
    {
        forecastRisk = "SAFE";
    }

    // 4. Sinh recommendation và autoAction
    if (forecastRisk == "SAFE")
    {
        recommendation = "No action needed";
        autoAction = "NONE";
    }
    else if (currentExtreme)
    {
        recommendation = "Emergency alert now";
        autoAction = "ALARM";
    }
    else if (currentDanger)
    {
        recommendation = "Turn fan/ventilation ON now";
        autoAction = "FAN_HIGH";
    }
    else if (currentWarning)
    {
        recommendation = "Turn fan LOW and monitor";
        autoAction = "FAN_LOW";
    }
    else
    {
        // Hiện tại còn an toàn, nhưng dự đoán tương lai có nguy cơ
        float nearestDanger = -1.0f;

        if (timeToTempDanger >= 0.0f && isfinite(timeToTempDanger))
        {
            nearestDanger = timeToTempDanger;
        }

        if (timeToHumiDanger >= 0.0f && isfinite(timeToHumiDanger))
        {
            if (nearestDanger < 0.0f || timeToHumiDanger < nearestDanger)
            {
                nearestDanger = timeToHumiDanger;
            }
        }

        if (futureExtreme)
        {
            recommendation = "Prepare emergency action";
            autoAction = "ALARM";
        }
        else if (futureDanger)
        {
            if (nearestDanger >= 0.0f)
            {
                if (nearestDanger <= PRE_ACT_MIN)
                {
                    recommendation = "Turn fan/ventilation ON now";
                    autoAction = "FAN_HIGH";
                }
                else if (nearestDanger <= HORIZON_MIN)
                {
                    recommendation = "Turn fan ON in " + String(nearestDanger - PRE_ACT_MIN, 1) + " min";
                    autoAction = "SCHEDULE_FAN";
                }
                else
                {
                    recommendation = "Monitor forecast trend";
                    autoAction = "FAN_LOW";
                }
            }
            else
            {
                recommendation = "Prepare ventilation";
                autoAction = "FAN_LOW";
            }
        }
        else if (futureWarning)
        {
            recommendation = "Prepare cooling";
            autoAction = "FAN_LOW";
        }
        else
        {
            recommendation = "No action needed";
            autoAction = "NONE";
        }
    }

    earlyWarning = (forecastRisk != "SAFE");

    Serial.println("===== TinyML Forecast Result =====");
    Serial.print("Current Temp: ");
    Serial.print(currentTemp, 2);
    Serial.print(" | Current Humi: ");
    Serial.println(currentHumi, 2);

    Serial.print("Predicted Temp 1h: ");
    Serial.println(predictedTemp1h, 2);

    Serial.print("Predicted Humi 1h: ");
    Serial.println(predictedHumi1h, 2);

    Serial.print("Max Temp considered: ");
    Serial.print(maxTemp, 2);
    Serial.print(" | Max Humi considered: ");
    Serial.println(maxHumi, 2);

    Serial.print("Current risk flags W/D/E: ");
    Serial.print(currentWarning);
    Serial.print("/");
    Serial.print(currentDanger);
    Serial.print("/");
    Serial.println(currentExtreme);

    Serial.print("Future risk flags W/D/E: ");
    Serial.print(futureWarning);
    Serial.print("/");
    Serial.print(futureDanger);
    Serial.print("/");
    Serial.println(futureExtreme);

    Serial.print("Forecast Risk: ");
    Serial.println(forecastRisk);

    Serial.print("Recommendation: ");
    Serial.println(recommendation);

    Serial.print("Auto Action: ");
    Serial.println(autoAction);

    if (timeToTempDanger >= 0.0f && isfinite(timeToTempDanger))
    {
        Serial.print("Time to temp danger: ");
        Serial.print(timeToTempDanger, 1);
        Serial.println(" min");
    }

    if (timeToHumiDanger >= 0.0f && isfinite(timeToHumiDanger))
    {
        Serial.print("Time to humi danger: ");
        Serial.print(timeToHumiDanger, 1);
        Serial.println(" min");
    }

    Serial.println("==================================");
}

void setupTinyML()
{
    Serial.println("TensorFlow Lite Forecast Init...");

    static tflite::MicroErrorReporter micro_error_reporter;
    error_reporter = &micro_error_reporter;

    model = tflite::GetModel(forecast_model_tflite);

    if (model->version() != TFLITE_SCHEMA_VERSION)
    {
        error_reporter->Report(
            "Model schema version %d != supported version %d",
            model->version(),
            TFLITE_SCHEMA_VERSION
        );
        return;
    }

    static tflite::AllOpsResolver resolver;

    static tflite::MicroInterpreter static_interpreter(
        model,
        resolver,
        tensor_arena,
        kTensorArenaSize,
        error_reporter
    );

    interpreter = &static_interpreter;

    TfLiteStatus allocate_status = interpreter->AllocateTensors();

    if (allocate_status != kTfLiteOk)
    {
        error_reporter->Report("AllocateTensors() failed");
        interpreter = nullptr;
        input = nullptr;
        output = nullptr;
        return;
    }

    input = interpreter->input(0);
    output = interpreter->output(0);

    Serial.print("Input dims size: ");
    Serial.println(input->dims->size);

    Serial.print("Input dims[1]: ");
    Serial.println(input->dims->data[1]);

    Serial.print("Output dims size: ");
    Serial.println(output->dims->size);

    Serial.print("Output dims[1]: ");
    Serial.println(output->dims->data[1]);

    if (input->dims->data[1] != 48)
    {
        Serial.println("WARNING: Model input size is not 48. Check forecast_model.h!");
    }

    if (output->dims->data[1] != 2)
    {
        Serial.println("WARNING: Model output size is not 2. Check forecast_model.h!");
    }

    Serial.println("TinyML Forecast model initialized.");
}

void tiny_ml_task(void *pvParameters)
{
    setupTinyML();

    if (interpreter == nullptr || input == nullptr || output == nullptr)
    {
        Serial.println("TinyML setup failed!");
        vTaskDelete(NULL);
    }

    SensorData data;

    while (1)
    {
        if (xQueuePeek(sensorQueue, &data, 0) == pdTRUE)
        {
            if (!isfinite(data.temperature) || !isfinite(data.humidity) ||
                data.temperature < -20.0f || data.humidity < 0.0f)
            {
                Serial.println("Invalid sensor data for TinyML, skip");
                vTaskDelay(1000 / portTICK_PERIOD_MS);
                continue;
            }

            unsigned long now = millis();

            if (now - lastForecastSample >= FORECAST_SAMPLE_MS)
            {
                lastForecastSample = now;

                addForecastHistory(data.temperature, data.humidity);

                Serial.print("Forecast history: ");
                Serial.print(historyCount);
                Serial.print("/");
                Serial.println(WINDOW);

                if (historyCount >= WINDOW)
                {
                    for (int i = 0; i < WINDOW; i++)
                    {
                        float tNorm = normalizeTemp(tempHistory[i]);
                        float hNorm = normalizeHumi(humiHistory[i]);

                        input->data.f[i * 2] = tNorm;
                        input->data.f[i * 2 + 1] = hNorm;
                    }

                    TfLiteStatus invoke_status = interpreter->Invoke();

                    if (invoke_status != kTfLiteOk)
                    {
                        error_reporter->Report("Invoke failed");

                        predictedTemp1h = data.temperature;
                        predictedHumi1h = data.humidity;
                        forecastRisk = "WARMUP";
                        recommendation = "Invoke failed";
                        autoAction = "NONE";
                        earlyWarning = false;

                        xSemaphoreGive(xLcdSemaphore);
                        vTaskDelay(1000 / portTICK_PERIOD_MS);
                        continue;
                    }

                    float outTempNorm = output->data.f[0];
                    float outHumiNorm = output->data.f[1];

                    Serial.print("Raw model output temp norm: ");
                    Serial.println(outTempNorm, 6);
                    Serial.print("Raw model output humi norm: ");
                    Serial.println(outHumiNorm, 6);

                    if (!isfinite(outTempNorm) || !isfinite(outHumiNorm))
                    {
                        Serial.println("Model output is NaN/Inf, fallback to current sensor value");

                        predictedTemp1h = data.temperature;
                        predictedHumi1h = data.humidity;

                        forecastRisk = "WARMUP";
                        recommendation = "Invalid model output";
                        autoAction = "NONE";
                        earlyWarning = false;

                        xSemaphoreGive(xLcdSemaphore);
                        vTaskDelay(1000 / portTICK_PERIOD_MS);
                        continue;
                    }

                    outTempNorm = clamp01(outTempNorm);
                    outHumiNorm = clamp01(outHumiNorm);

                    predictedTemp1h = denormalizeTemp(outTempNorm);
                    predictedHumi1h = denormalizeHumi(outHumiNorm);

                    if (!isfinite(predictedTemp1h) || !isfinite(predictedHumi1h))
                    {
                        Serial.println("Denormalized prediction is NaN/Inf, fallback to current sensor value");

                        predictedTemp1h = data.temperature;
                        predictedHumi1h = data.humidity;

                        forecastRisk = "WARMUP";
                        recommendation = "Invalid denormalized output";
                        autoAction = "NONE";
                        earlyWarning = false;

                        xSemaphoreGive(xLcdSemaphore);
                        vTaskDelay(1000 / portTICK_PERIOD_MS);
                        continue;
                    }

                    updateForecastDecision(data.temperature, data.humidity);

                    xSemaphoreGive(xLcdSemaphore);
                }
                else
                {
                    predictedTemp1h = data.temperature;
                    predictedHumi1h = data.humidity;
                    forecastRisk = "WARMUP";
                    recommendation = "Collecting history";
                    autoAction = "NONE";
                    earlyWarning = false;

                    xSemaphoreGive(xLcdSemaphore);
                }
            }
        }

        vTaskDelay(1000 / portTICK_PERIOD_MS);
    }
}