// Desktop simulator entry point. Runs the real display Controller on a single
// cooperative loop on the main thread (LVGL/SDL must stay on the main thread on
// macOS), driving the firmware's loop methods directly since the FreeRTOS tasks
// are no-ops in the simulator.
#include "ESPAsyncWebServer.h"
#include "SdlDriver.h"
#include <Arduino.h>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <display/core/Controller.h>
#include <display/plugins/ShotHistoryPlugin.h>
#include <display/ui/default/DefaultUI.h>
#include <display/ui/default/JazzTheme.h>

// The generated UI event handlers reference this global (see main.h on device).
Controller controller;

int main(int argc, char **argv) {
    // Optional: `--screenshot <path> [delayMs]` renders for a bit, saves a BMP, exits.
    const char *shotPath = nullptr;
    unsigned long shotDelayMs = 4000;
    const char *screenArg = nullptr;
    int themeArg = -1;
    float scaleArg = -1.0f;
    bool nightArg = false;
    bool apMode = false; // `--ap`: no Wi-Fi credentials, so setupWifi() falls back to the access point
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--ap") == 0)
            apMode = true;
        if (strcmp(argv[i], "--night") == 0)
            nightArg = true;
        if (strcmp(argv[i], "--screen") == 0 && i + 1 < argc)
            screenArg = argv[++i];
        if (strcmp(argv[i], "--theme") == 0 && i + 1 < argc)
            themeArg = atoi(argv[++i]);
        if (strcmp(argv[i], "--scale") == 0 && i + 1 < argc)
            scaleArg = strtof(argv[++i], nullptr);
        if (strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc) {
            shotPath = argv[++i];
            if (i + 1 < argc)
                shotDelayMs = strtoul(argv[i + 1], nullptr, 10);
        }
    }

    controller.setup(); // builds the UI, installs the SDL driver, marks screen ready

    // The sim has a real network (the WebUI is reachable), so present as Wi-Fi
    // connected: seeding credentials sends setupWifi() down the STA path, and the
    // WiFi shim's begin() reports WL_CONNECTED. This makes the standby screen show
    // the clock and Wi-Fi icon (and avoids captive-portal AP mode). Seed only once.
    Settings &settings = controller.getSettings();
    if (themeArg >= 0 && themeArg <= 2) {
        settings.setThemeMode(themeArg);
    }
    if (screenArg != nullptr) {
        settings.setSetupDone(true);
    }
    if (apMode) {
        settings.setWifiSsid(""); // also drops credentials saved by an earlier run; the next normal run re-seeds
        settings.setWifiPassword("");
    } else {
        if (settings.getWifiSsid().isEmpty())
            settings.setWifiSsid("GaggiMate-Sim");
        if (settings.getWifiPassword().isEmpty())
            settings.setWifiPassword("simulator");
    }

    SdlDriver *drv = SdlDriver::getInstance();
    DefaultUI *ui = controller.getUI();
    const unsigned long start = millis();
    bool screenApplied = (screenArg == nullptr);
    unsigned long screenAppliedAt = start;
    bool shotTaken = false;
    bool stopShotForSummary = false;
    bool shotStopped = false;
    bool simulatePour = false;
    unsigned long lastPourTick = 0;

    while (!drv->shouldQuit()) {
        controller.loop();      // connection lifecycle, comms pump, plugins
        controller.loopLogic(); // process + control logic (normally a FreeRTOS task)

        if (!screenApplied && controller.isReady() && ui != nullptr && millis() - start >= 1200 &&
            lv_disp_get_default()->scr_to_load == nullptr) {
            screenApplied = true;
            screenAppliedAt = millis();
            ui->onWelcomeContinue();
            if (themeArg >= 0 && themeArg <= 2) {
                settings.setThemeMode(themeArg);
                ui->applyTheme();
            }
            if (nightArg) {
                JazzTheme::setNightPreview(true);
            }
            if (scaleArg >= 0.0f) {
                g_simScaleTarget = scaleArg;
                g_simScaleOffset = 0.0f;
            }
            if (strcmp(screenArg, "standby") == 0) {
                controller.setMode(MODE_STANDBY);
                ui->changeScreen(SCREEN_ID_STANDBY_SCREEN);
            } else if (strcmp(screenArg, "brew") == 0) {
                controller.setMode(MODE_BREW);
                ui->changeScreen(SCREEN_ID_BREW_SCREEN);
            } else if (strcmp(screenArg, "steam") == 0) {
                controller.setMode(MODE_STEAM);
                ui->changeScreen(SCREEN_ID_STEAM_SCREEN);
            } else if (strcmp(screenArg, "status") == 0) {
                controller.setMode(MODE_BREW);
                controller.activate(true);
                ui->changeScreen(SCREEN_ID_STATUS_SCREEN);
            } else if (strcmp(screenArg, "chart") == 0) {
                settings.setStatusDisplayMode(STATUS_DISPLAY_CHART);
                controller.setMode(MODE_BREW);
                controller.activate(true);
                ui->changeScreen(SCREEN_ID_STATUS_SCREEN);
                simulatePour = true;
            } else if (strcmp(screenArg, "summary") == 0) {
                settings.setStatusDisplayMode(0);
                controller.setMode(MODE_BREW);
                controller.activate(true);
                ui->changeScreen(SCREEN_ID_STATUS_SCREEN);
                stopShotForSummary = true;
                simulatePour = true;
            } else if (strcmp(screenArg, "menu") == 0) {
                ui->changeScreen(SCREEN_ID_MENU_SCREEN_NEW);
            } else if (strcmp(screenArg, "water") == 0) {
                controller.setMode(MODE_WATER);
                ui->changeScreen(SCREEN_ID_WATER_SCREEN);
            } else if (strcmp(screenArg, "profile") == 0) {
                ui->onProfileSwitch();
            }
        }

        if (simulatePour && screenApplied && controller.getProcess() != nullptr &&
            millis() - screenAppliedAt >= 200 && millis() - lastPourTick >= 100) {
            lastPourTick = millis();
            g_simScaleTarget += 2.8f;
        }
        if (stopShotForSummary && !shotStopped && screenApplied && millis() - screenAppliedAt >= 1600) {
            controller.deactivate();
            shotStopped = true;
        }

        // Shot history sampling normally runs in its own FreeRTOS task (a no-op in
        // the sim), so drive record() here at its native cadence.
        {
            static unsigned long lastShotSample = 0;
            if (millis() - lastShotSample >= SHOT_LOG_SAMPLE_INTERVAL_MS) {
                lastShotSample = millis();
                ShotHistory.record();
            }
        }

        if (ui) {
            ui->loop();
            ui->loopProfiles();
        }
        gm_web_pump(); // service the embedded WebUI HTTP/WS server

        // Delete-all runs on its own task on the device (a no-op in the sim), so run it here
        if (ShotHistory.isDeleteAllInProgress()) {
            ShotHistory.runDeleteAll();
        }

        // Settings persistence normally runs in a deferred save task (a no-op in the
        // sim), so flush dirty settings to NVS periodically. save(true) is a cheap
        // no-op when nothing changed.
        {
            static unsigned long lastSave = 0;
            if (millis() - lastSave >= 2000) {
                lastSave = millis();
                controller.getSettings().save(true);
            }
        }

        // Simulated Bluetooth scale: feed the weight chosen with keys 0/3/4/5/6 into the controller like a
        // real scale would, settling over a few readings.
        {
            static unsigned long lastScale = 0;
            static float scaleWeight = 0.0f;
            if (g_simScaleTarget >= 0.0f && millis() - lastScale >= 100) {
                lastScale = millis();
                const float net = g_simScaleTarget - g_simScaleOffset; // what the scale displays after its last tare
                scaleWeight += (net - scaleWeight) * 0.35f;
                if (fabsf(net - scaleWeight) < 0.05f)
                    scaleWeight = net;
                controller.onVolumetricMeasurement(scaleWeight, VolumetricMeasurementSource::BLUETOOTH);
            }
        }

        drv->pumpAndRender();

        if (shotPath && !shotTaken && screenApplied && millis() - screenAppliedAt >= shotDelayMs) {
            drv->screenshot(shotPath);
            shotTaken = true;
            break;
        }
        delay(5);
    }
    return 0;
}
