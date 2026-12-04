#include <android_native_app_glue.h>
#include <android/input.h>
#include <android/keycodes.h>
#include <android/sensor.h>
#include <jni.h>
#include <cmath>
#include <algorithm>
#include "game/game_engine.hpp"
#include "core/log.hpp"

namespace {

struct AppContext {
    sp::GameEngine engine;
    bool animating = false;
    android_app* app = nullptr;
    JNIEnv* jniEnv = nullptr;
    jmethodID hapticMethod = nullptr;
    jmethodID rotationMethod = nullptr;
    jmethodID shareTrackMethod = nullptr;
    jmethodID readClipboardMethod = nullptr;

    // Native NDK Accelerometer for smooth analog tilt steering
    ASensorManager* sensorManager = nullptr;
    const ASensor* accelerometer = nullptr;
    ASensorEventQueue* sensorEventQueue = nullptr;
    float tiltFiltered = 0.0f;
    int displayRotation = 1; // 1 = ROTATION_90 (standard landscape), 3 = ROTATION_270 (reverse landscape)
    int rotationPollCounter = 0;
};

void refreshDisplayRotation(AppContext* ctx) {
    if (ctx && ctx->jniEnv && ctx->rotationMethod && ctx->app && ctx->app->activity) {
        jint rot = ctx->jniEnv->CallIntMethod(ctx->app->activity->clazz, ctx->rotationMethod);
        if (ctx->jniEnv->ExceptionCheck()) {
            ctx->jniEnv->ExceptionClear();
        } else {
            ctx->displayRotation = rot;
        }
    }
}

void initJniBridge(AppContext* ctx) {
    if (!ctx || !ctx->app || !ctx->app->activity || !ctx->app->activity->vm) return;
    JavaVM* vm = ctx->app->activity->vm;
    if (vm->AttachCurrentThread(&ctx->jniEnv, nullptr) == JNI_OK && ctx->jniEnv) {
        jclass cls = ctx->jniEnv->GetObjectClass(ctx->app->activity->clazz);
        if (cls) {
            ctx->hapticMethod = ctx->jniEnv->GetMethodID(cls, "triggerHaptic", "(II)V");
            ctx->rotationMethod = ctx->jniEnv->GetMethodID(cls, "getDisplayRotation", "()I");
            ctx->shareTrackMethod = ctx->jniEnv->GetMethodID(cls, "shareTrackCode", "(Ljava/lang/String;)V");
            ctx->readClipboardMethod = ctx->jniEnv->GetMethodID(cls, "readClipboardText", "()Ljava/lang/String;");
            jmethodID saveDirMethod = ctx->jniEnv->GetMethodID(cls, "getSaveDir", "()Ljava/lang/String;");
            if (saveDirMethod) {
                auto jDir = static_cast<jstring>(ctx->jniEnv->CallObjectMethod(ctx->app->activity->clazz, saveDirMethod));
                if (ctx->jniEnv->ExceptionCheck()) {
                    ctx->jniEnv->ExceptionClear();
                } else if (jDir) {
                    const char* utf = ctx->jniEnv->GetStringUTFChars(jDir, nullptr);
                    if (utf) {
                        ctx->engine.setSaveDir(utf);
                        ctx->jniEnv->ReleaseStringUTFChars(jDir, utf);
                    }
                    ctx->jniEnv->DeleteLocalRef(jDir);
                }
            }
            ctx->jniEnv->DeleteLocalRef(cls);
        }
        refreshDisplayRotation(ctx);
    }
    ctx->engine.setHapticCallback([ctx](int durMs, int amp) {
        if (ctx->jniEnv && ctx->hapticMethod && ctx->app && ctx->app->activity) {
            ctx->jniEnv->CallVoidMethod(ctx->app->activity->clazz, ctx->hapticMethod, durMs, amp);
        }
    });
    ctx->engine.setExitCallback([ctx]() {
        if (ctx->app && ctx->app->activity) {
            SP_LOGI("User requested Exit Game -> ANativeActivity_finish");
            ANativeActivity_finish(ctx->app->activity);
        }
    });
    ctx->engine.setShareTrackCallback([ctx](const std::string& code) {
        if (ctx->jniEnv && ctx->shareTrackMethod && ctx->app && ctx->app->activity) {
            jstring jCode = ctx->jniEnv->NewStringUTF(code.c_str());
            if (jCode) {
                ctx->jniEnv->CallVoidMethod(ctx->app->activity->clazz, ctx->shareTrackMethod, jCode);
                if (ctx->jniEnv->ExceptionCheck()) ctx->jniEnv->ExceptionClear();
                ctx->jniEnv->DeleteLocalRef(jCode);
            }
        }
    });
    ctx->engine.setReadClipboardCallback([ctx]() -> std::string {
        std::string out;
        if (ctx->jniEnv && ctx->readClipboardMethod && ctx->app && ctx->app->activity) {
            auto jTxt = static_cast<jstring>(ctx->jniEnv->CallObjectMethod(
                    ctx->app->activity->clazz, ctx->readClipboardMethod));
            if (ctx->jniEnv->ExceptionCheck()) {
                ctx->jniEnv->ExceptionClear();
            } else if (jTxt) {
                const char* utf = ctx->jniEnv->GetStringUTFChars(jTxt, nullptr);
                if (utf) {
                    out = utf;
                    ctx->jniEnv->ReleaseStringUTFChars(jTxt, utf);
                }
                ctx->jniEnv->DeleteLocalRef(jTxt);
            }
        }
        return out;
    });
}

void initSensors(AppContext* ctx) {
    if (!ctx || !ctx->app) return;
    ctx->sensorManager = ASensorManager_getInstanceForPackage("com.superpistas.game");
    if (!ctx->sensorManager) return;
    // Prefer hardware-fused Gravity sensor (immune to linear hand shakes); fall back to Accelerometer
    ctx->accelerometer = ASensorManager_getDefaultSensor(ctx->sensorManager, ASENSOR_TYPE_GRAVITY);
    if (!ctx->accelerometer) {
        ctx->accelerometer = ASensorManager_getDefaultSensor(ctx->sensorManager, ASENSOR_TYPE_ACCELEROMETER);
    }
    if (ctx->accelerometer) {
        ctx->sensorEventQueue = ASensorManager_createEventQueue(
                ctx->sensorManager, ctx->app->looper, LOOPER_ID_USER, nullptr, nullptr);
        SP_LOGI("Tilt sensor initialized: %s (type=%d)",
                ASensor_getName(ctx->accelerometer), ASensor_getType(ctx->accelerometer));
    } else {
        SP_LOGW("No gravity/accelerometer sensor found on this device");
    }
}

void enableAccelerometer(AppContext* ctx, bool enable) {
    if (!ctx || !ctx->accelerometer || !ctx->sensorEventQueue) return;
    if (enable) {
        ASensorEventQueue_enableSensor(ctx->sensorEventQueue, ctx->accelerometer);
        // 100 Hz (10,000 us) for low-latency responsive tilt steering
        ASensorEventQueue_setEventRate(ctx->sensorEventQueue, ctx->accelerometer, 10000);
    } else {
        ASensorEventQueue_disableSensor(ctx->sensorEventQueue, ctx->accelerometer);
    }
}

void pollAccelerometer(AppContext* ctx) {
    if (!ctx || !ctx->sensorEventQueue) return;

    // Periodically check display rotation (handles flipping phone 180 deg in sensorLandscape)
    if (++ctx->rotationPollCounter >= 30) {
        ctx->rotationPollCounter = 0;
        refreshDisplayRotation(ctx);
    }

    ASensorEvent event;
    while (ASensorEventQueue_getEvents(ctx->sensorEventQueue, &event, 1) > 0) {
        if (event.type == ASENSOR_TYPE_GRAVITY || event.type == ASENSOR_TYPE_ACCELEROMETER) {
            // Guard against un-tilted Android Studio emulators (which report portrait gravity (0, 9.81, 0))
            // or a phone held strictly upright in portrait: valid landscape tilt has strong X/Z gravity.
            float ax = event.acceleration.x;
            float ay = event.acceleration.y;
            float az = event.acceleration.z;
            float xzMag = std::sqrt(ax * ax + az * az);
            if (std::fabs(ay) > 7.2f && xzMag < 2.8f) {
                ctx->tiltFiltered = 0.0f;
                ctx->engine.input().tiltSteer = 0.0f;
                continue;
            }

            // In ROTATION_90 (standard landscape, top on left): tilting right -> ay > 0, tilting left -> ay < 0.
            // In ROTATION_270 (reverse landscape, top on right): sign flips!
            float sign = (ctx->displayRotation == 3) ? -1.0f : 1.0f;
            float rawAy = ay * sign;

            // Smooth low-pass filter to remove hand micro-jitter while keeping fast snap
            float alpha = (event.type == ASENSOR_TYPE_GRAVITY) ? 0.45f : 0.28f;
            ctx->tiltFiltered = ctx->tiltFiltered * (1.0f - alpha) + rawAy * alpha;

            // Deadzone (~1.4 deg) + full lock at ~25 deg (4.15 m/s^2) + gentle precision curve
            constexpr float kDeadzone = 0.24f;
            constexpr float kFullTilt = 4.15f;
            float absVal = std::fabs(ctx->tiltFiltered);
            float mapped = 0.0f;
            if (absVal > kDeadzone) {
                float norm = sp::saturate((absVal - kDeadzone) / (kFullTilt - kDeadzone));
                mapped = std::pow(norm, 1.18f) * (ctx->tiltFiltered >= 0.0f ? 1.0f : -1.0f);
            }
            ctx->engine.input().tiltSteer = sp::clampf(mapped, -1.0f, 1.0f);
        }
    }
}

void handleCmd(android_app* app, int32_t cmd) {
    auto* ctx = static_cast<AppContext*>(app->userData);
    switch (cmd) {
        case APP_CMD_INIT_WINDOW:
            if (app->window) {
                refreshDisplayRotation(ctx);
                if (ctx->engine.initWindow(app->window)) {
                    ctx->animating = true;
                    enableAccelerometer(ctx, true);
                }
            }
            break;
        case APP_CMD_TERM_WINDOW:
            ctx->animating = false;
            enableAccelerometer(ctx, false);
            ctx->engine.termWindow();
            break;
        case APP_CMD_GAINED_FOCUS:
            refreshDisplayRotation(ctx);
            ctx->animating = ctx->engine.isReady();
            ctx->engine.onFocusChanged(true);
            enableAccelerometer(ctx, true);
            break;
        case APP_CMD_LOST_FOCUS:
            ctx->animating = false;
            enableAccelerometer(ctx, false);
            ctx->engine.onFocusChanged(false);
            ctx->engine.setPaused(true);
            ctx->engine.input().clearAllPointers();
            break;
        case APP_CMD_PAUSE:
            ctx->animating = false;
            enableAccelerometer(ctx, false);
            ctx->engine.onFocusChanged(false);
            ctx->engine.setPaused(true);
            break;
        case APP_CMD_CONFIG_CHANGED:
            refreshDisplayRotation(ctx);
            break;
        default:
            break;
    }
}

int32_t handleInput(android_app* app, AInputEvent* event) {
    auto* ctx = static_cast<AppContext*>(app->userData);
    auto& inp = ctx->engine.input();
    int32_t type = AInputEvent_getType(event);

    if (type == AINPUT_EVENT_TYPE_MOTION) {
        int32_t source = AInputEvent_getSource(event);

        // Bluetooth Gamepad Analog Stick & Triggers
        if ((source & AINPUT_SOURCE_JOYSTICK) == AINPUT_SOURCE_JOYSTICK) {
            float axisX = AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_X, 0);
            float rTrig = AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_RTRIGGER, 0);
            float lTrig = AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_LTRIGGER, 0);
            float gas   = AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_GAS, 0);
            float brake = AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_BRAKE, 0);
            inp.padSteer = (std::fabs(axisX) > 0.10f) ? axisX : 0.0f;
            inp.padThrottle = std::max(rTrig, gas);
            inp.padBrake = std::max(lTrig, brake);
            return 1;
        }

        // Multitouch Screen Input
        float w = static_cast<float>(std::max(1, ctx->engine.screenWidth()));
        float h = static_cast<float>(std::max(1, ctx->engine.screenHeight()));
        int32_t actionFull = AMotionEvent_getAction(event);
        int32_t action = actionFull & AMOTION_EVENT_ACTION_MASK;
        int32_t ptrIdx = (actionFull & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;

        switch (action) {
            case AMOTION_EVENT_ACTION_DOWN:
            case AMOTION_EVENT_ACTION_POINTER_DOWN: {
                int32_t id = AMotionEvent_getPointerId(event, ptrIdx);
                float nx = AMotionEvent_getX(event, ptrIdx) / w;
                float ny = AMotionEvent_getY(event, ptrIdx) / h;
                inp.pointerDown(id, nx, ny);
                return 1;
            }
            case AMOTION_EVENT_ACTION_MOVE: {
                size_t count = AMotionEvent_getPointerCount(event);
                for (size_t i = 0; i < count; ++i) {
                    int32_t id = AMotionEvent_getPointerId(event, i);
                    float nx = AMotionEvent_getX(event, i) / w;
                    float ny = AMotionEvent_getY(event, i) / h;
                    inp.pointerMove(id, nx, ny);
                }
                return 1;
            }
            case AMOTION_EVENT_ACTION_UP:
            case AMOTION_EVENT_ACTION_POINTER_UP: {
                int32_t id = AMotionEvent_getPointerId(event, ptrIdx);
                inp.pointerUp(id);
                return 1;
            }
            case AMOTION_EVENT_ACTION_CANCEL:
                inp.clearAllPointers();
                return 1;
            default:
                break;
        }
    } else if (type == AINPUT_EVENT_TYPE_KEY) {
        int32_t code = AKeyEvent_getKeyCode(event);
        int32_t action = AKeyEvent_getAction(event);
        bool down = (action == AKEY_EVENT_ACTION_DOWN);
        bool repeat = (AKeyEvent_getRepeatCount(event) > 0);

        switch (code) {
            case AKEYCODE_DPAD_LEFT:
            case AKEYCODE_A:
                inp.keyLeft = down; return 1;
            case AKEYCODE_DPAD_RIGHT:
            case AKEYCODE_D:
                inp.keyRight = down; return 1;
            case AKEYCODE_DPAD_UP:
            case AKEYCODE_W:
            case AKEYCODE_BUTTON_A:
                inp.keyGas = down; return 1;
            case AKEYCODE_DPAD_DOWN:
            case AKEYCODE_S:
            case AKEYCODE_SPACE:
            case AKEYCODE_BUTTON_B:
            case AKEYCODE_BUTTON_X:
                inp.keyBrake = down; return 1;
            case AKEYCODE_R:
            case AKEYCODE_BUTTON_Y:
                if (down && !repeat) inp.hwRestart = true; return 1;
            case AKEYCODE_DEL:
            case AKEYCODE_BUTTON_L1:
                if (down && !repeat) inp.hwRespawn = true; return 1;
            case AKEYCODE_C:
            case AKEYCODE_BUTTON_R1:
                if (down && !repeat) inp.hwCamToggle = true; return 1;
            case AKEYCODE_BACK:
            case AKEYCODE_ESCAPE:
            case AKEYCODE_P:
            case AKEYCODE_BUTTON_START:
                if (down && !repeat) inp.hwPauseToggle = true; return 1;
            default:
                break;
        }
    }
    return 0;
}

} // namespace

void android_main(android_app* app) {
    AppContext ctx{};
    ctx.app = app;
    app->userData = &ctx;
    app->onAppCmd = handleCmd;
    app->onInputEvent = handleInput;

    initJniBridge(&ctx);
    initSensors(&ctx);
    SP_LOGI("SuperPistas android_main started");

    while (true) {
        int ident = 0;
        int events = 0;
        android_poll_source* source = nullptr;
        int timeoutMs = ctx.animating ? 0 : -1;

        while ((ident = ALooper_pollOnce(timeoutMs, nullptr, &events, reinterpret_cast<void**>(&source))) >= 0) {
            if (source) {
                source->process(app, source);
            }
            if (ident == LOOPER_ID_USER) {
                pollAccelerometer(&ctx);
            }
            if (app->destroyRequested) {
                SP_LOGI("SuperPistas destroy requested");
                enableAccelerometer(&ctx, false);
                if (ctx.sensorManager && ctx.sensorEventQueue) {
                    ASensorManager_destroyEventQueue(ctx.sensorManager, ctx.sensorEventQueue);
                }
                ctx.engine.termWindow();
                if (ctx.jniEnv && app->activity && app->activity->vm) {
                    app->activity->vm->DetachCurrentThread();
                }
                return;
            }
            timeoutMs = ctx.animating ? 0 : -1;
        }

        if (ctx.animating && ctx.engine.isReady()) {
            pollAccelerometer(&ctx);
            ctx.engine.tickFrame();
        }
    }
}
