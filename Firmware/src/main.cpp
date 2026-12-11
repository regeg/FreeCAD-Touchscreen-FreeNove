/**
 * @file main.cpp
 * @brief Application logic for the FreeCAD Touchscreen v1.0 firmware.
 *
 * Owns the LVGL controls, local Main and Sketcher layouts, and the USB serial
 * session. FreeCAD selects the root screen, reports command state, and runs
 * commands. The panel chooses the labels, icons, tap actions, and hold menus.
 *
 * Requirements:
 * - Build for the Freenove FNK0104S ESP32-S3 panel in 480 x 320 landscape
 *   using the fnk0104s_touch_test PlatformIO environment.
 * - Use a FreeCAD controller that speaks protocol 1 over USB serial at
 *   115200 baud. Frames are newline-delimited.
 * - Keep the grid hidden until the host completes the handshake and selects
 *   a screen. Invalidate touches and state replies when the layout changes.
 * - Permit one outstanding command request at a time. Show its receipt and
 *   dispatch result, and clear transient status after five seconds.
 * - After two minutes offline, darken the screen and reduce CPU speed while
 *   continuing to poll for touch and host traffic. Resume the screen on wake.
 */
// FreeCAD Touchscreen v1.0
#include <Arduino.h>
#include <stdlib.h>
#include <string.h>

#include "display.h"
#include "menus.h"
#include "touch_icons.h"

LV_FONT_DECLARE(header_bold);
LV_FONT_DECLARE(header_italic);

namespace {
// v1.0 keeps protocol 1 so existing FreeCAD controllers can reconnect unchanged.
constexpr char version[] = "1";
constexpr char revision[] = "v1.0";
constexpr unsigned long statusLifetime = 5000;
constexpr unsigned long standbyDelay = 120000;
constexpr unsigned long standbyPollDelay = 25;
constexpr uint32_t standbyCpuMhz = 80;
constexpr unsigned long heartbeatTimeout = 3000;
constexpr unsigned long layoutSyncTimeout = 3000;
constexpr unsigned long commandTimeout = 5000;
constexpr size_t slots = 12;
constexpr size_t maxWatched = 48;
constexpr size_t width = 108;
constexpr size_t height = 80;

enum class Page { none, main, sketch };

struct Button {
    lv_obj_t *widget;
    lv_obj_t *icon;
    lv_obj_t *label;
    lv_obj_t *submenuDots;
    unsigned long pressedGeneration;
    bool held;
};

struct WatchedCommand {
    const char *name;
    char state;
};

Display screen;
Button buttons[slots]{};
WatchedCommand watched[maxWatched]{};
size_t watchCount = 0;
lv_obj_t *header;
lv_obj_t *screenName;
lv_obj_t *offlineMessage;
lv_obj_t *status;
lv_obj_t *connectionLight;
Page page = Page::none;
const MenuEntry *submenu = nullptr;
const MenuEntry back{"Back", nullptr, nullptr, 0};
unsigned long generation = 0;
unsigned long requestId = 0;
unsigned long pendingRequest = 0;
unsigned long requestTime = 0;
unsigned long lastHostMessage = 0;
unsigned long lastHello = 0;
unsigned long lastWatch = 0;
unsigned long layoutSyncStarted = 0;
bool connected = false;
bool haveStates = false;
bool statusVisible = false;
bool standby = false;
unsigned long statusTime = 0;
unsigned long disconnectedAt = 0;
uint32_t awakeCpuMhz = 0;

/**
 * @brief Set the transient header status and restart its expiry timer.
 * @param message Text to display, or nullptr to show the revision.
 */
void showStatus(const char *message = nullptr)
{
    statusVisible = message != nullptr;
    statusTime = millis();
    lv_label_set_text(status, message ? message : revision);
}

/**
 * @brief Leave standby and restart the offline timer if the panel was asleep.
 * Restores the saved CPU frequency and turns on the backlight.
 */
void wakePanel()
{
    if (!standby) return;
    standby = false;
    if (awakeCpuMhz != 0) setCpuFrequencyMhz(awakeCpuMhz);
    screen.setBacklight(true);
    disconnectedAt = millis();
}

/**
 * @brief Return the serial screen ID for the current root page.
 * Call from an active page. Opening a submenu leaves its root ID in effect.
 */
const char *pageName()
{
    return page == Page::sketch ? "SKETCH" : "MAIN";
}

/**
 * @brief Find the menu entry assigned to a visible grid position.
 * @param index Zero-based slot index in the 12-slot grid.
 * @return The entry, Back for the final submenu slot, or nullptr if unused.
 */
const MenuEntry *entryAt(size_t index)
{
    if (submenu != nullptr) {
        if (index == slots - 1) return &back;
        return index < submenu->optionCount ? &submenu->options[index] : nullptr;
    }
    if (page == Page::sketch) return &sketchMenu[index];
    return page == Page::main && index < sizeof(mainMenu) / sizeof(*mainMenu)
        ? &mainMenu[index] : nullptr;
}

/**
 * @brief Read the most recent state for a watched command.
 * @param command FreeCAD command identifier, which may be nullptr.
 * @return '0' for unavailable or unknown, '1' for available, or '2' for active.
 */
char commandState(const char *command)
{
    if (command != nullptr) {
        for (size_t i = 0; i < watchCount; ++i) {
            if (strcmp(watched[i].name, command) == 0) return watched[i].state;
        }
    }
    return '0';
}

/**
 * @brief Register a command for state updates on the current layout.
 * @param command FreeCAD command identifier. Null IDs and duplicates are ignored.
 * New commands start unavailable until the host reports their state.
 */
void watchCommand(const char *command)
{
    if (command == nullptr || watchCount == maxWatched) return;
    for (size_t i = 0; i < watchCount; ++i) {
        if (strcmp(watched[i].name, command) == 0) return;
    }
    watched[watchCount++] = {command, '0'};
}

/**
 * @brief Check whether any choice in a button's hold menu is available.
 * @param entry Menu entry associated with the button.
 * @return True if at least one submenu command can be used.
 */
bool canHold(const MenuEntry &entry)
{
    for (size_t i = 0; i < entry.optionCount; ++i) {
        if (commandState(entry.options[i].command) != '0') return true;
    }
    return false;
}

/**
 * @brief Update the visible controls using the cached host command states.
 * Dim unavailable tap actions, keep available hold menus discoverable, and
 * outline active toggles in green.
 */
void applyStates()
{
    for (size_t i = 0; i < slots; ++i) {
        const MenuEntry *entry = entryAt(i);
        if (entry == nullptr || entry->label == nullptr) continue;
        auto &button = buttons[i];
        const char state = commandState(entry->command);
        const bool tap = entry == &back || state != '0';
        const bool hold = canHold(*entry);
        lv_obj_set_style_opa(button.widget, tap || hold ? LV_OPA_COVER : LV_OPA_40, 0);
        lv_obj_set_style_opa(button.icon, tap ? LV_OPA_COVER : LV_OPA_50, 0);
        lv_obj_set_style_opa(button.label, tap ? LV_OPA_COVER : LV_OPA_50, 0);
        lv_obj_set_style_opa(button.submenuDots, hold ? LV_OPA_COVER : LV_OPA_50, 0);
        lv_obj_set_style_border_width(button.widget, state == '2' ? 3 : 0, 0);
        lv_obj_set_style_border_color(button.widget, lv_palette_main(LV_PALETTE_GREEN), 0);
    }
}

/**
 * @brief Send the current layout generation and ordered command IDs to FreeCAD.
 * The host returns states in the same order. Sending the frame updates the
 * time used to schedule retries while a reply is pending.
 */
void sendWatch()
{
    char frame[2048];
    size_t length = snprintf(frame, sizeof(frame), "WATCH|%lu|", generation);
    for (size_t i = 0; i < watchCount; ++i) {
        const int written = snprintf(frame + length, sizeof(frame) - length,
                                     "%s%s", i == 0 ? "" : ",", watched[i].name);
        if (written < 0 || static_cast<size_t>(written) >= sizeof(frame) - length - 1) return;
        length += written;
    }
    frame[length++] = '\n';
    Serial.write(reinterpret_cast<const uint8_t *>(frame), length);
    lastWatch = millis();
}

/**
 * @brief Rebind the grid to the current root page or submenu.
 * Advance the layout generation, reset old presses and watched states, then
 * update the labels and icons and request state for the new layout.
 */
void showLayout()
{
    // Discard touches and command-state replies from the previous layout.
    if (++generation == 0) ++generation;
    haveStates = false;
    watchCount = 0;
    if (page != Page::none) {
        layoutSyncStarted = millis();
        const char *title = submenu ? submenu->label : page == Page::sketch ? "Sketcher" : "Main";
        lv_label_set_text(screenName, title);
        lv_obj_clear_flag(screenName, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(offlineMessage, LV_OBJ_FLAG_HIDDEN);
    }
    for (size_t i = 0; i < slots; ++i) {
        auto &button = buttons[i];
        button.pressedGeneration = 0;
        const MenuEntry *entry = entryAt(i);
        if (entry == nullptr || entry->label == nullptr) {
            lv_obj_add_flag(button.widget, LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        watchCommand(entry->command);
        for (size_t option = 0; option < entry->optionCount; ++option) {
            watchCommand(entry->options[option].command);
        }
        // The explicit break keeps this label on two lines on both pages.
        const bool multiTransform = entry->command != nullptr &&
                                    strcmp(entry->command, "PartDesign_MultiTransform") == 0;
        lv_label_set_text(button.label, multiTransform ? "Multi-\nTransform" : entry->label);
        if (entry->optionCount != 0) {
            lv_obj_clear_flag(button.submenuDots, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(button.submenuDots, LV_OBJ_FLAG_HIDDEN);
        }
        const auto *icon = findTouchIcon(entry == &back ? "Back" : entry->command);
        if (icon != nullptr) {
            lv_img_set_src(button.icon, icon);
            lv_obj_clear_flag(button.icon, LV_OBJ_FLAG_HIDDEN);
            lv_obj_align(button.icon, LV_ALIGN_CENTER, 0, multiTransform ? -20 : -16);
            lv_obj_align(button.label, LV_ALIGN_CENTER, 0, multiTransform ? 13 : 19);
        } else {
            lv_obj_add_flag(button.icon, LV_OBJ_FLAG_HIDDEN);
            lv_obj_center(button.label);
        }
        lv_obj_clear_flag(button.widget, LV_OBJ_FLAG_HIDDEN);
    }
    applyStates();
    if (page != Page::none) sendWatch();
}

/**
 * @brief Reset the connection and show the offline screen.
 * @param message Centered text explaining the current offline state.
 * Clears the active layout and pending command and makes HELLO due again.
 */
void disconnect(const char *message)
{
    if (connected) disconnectedAt = millis();
    connected = false;
    page = Page::none;
    submenu = nullptr;
    pendingRequest = 0;
    showLayout();
    lv_obj_add_flag(screenName, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(offlineMessage, message);
    lv_obj_clear_flag(offlineMessage, LV_OBJ_FLAG_HIDDEN);
    showStatus();
    lv_obj_set_style_bg_opa(connectionLight, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(connectionLight, 2, 0);
    lastHello = millis() - 1000;
}

/**
 * @brief Handle one complete inbound protocol frame.
 * @param line Writable, null-terminated frame with the line ending removed.
 * Processes handshake, heartbeat, screen, state, and command feedback. Layout
 * generations and request IDs identify replies that still apply.
 */
void receive(char *line)
{
    if (strncmp(line, "WELCOME|", 8) == 0) {
        if (strcmp(line + 8, version) != 0) {
            disconnect("Protocol mismatch");
            lastHello = millis();
            return;
        }
        if (standby) {
            // Restart the handshake after restoring the clock. The host may
            // have sent SCREEN immediately after this wake-up WELCOME.
            wakePanel();
            return;
        }
        if (!connected) layoutSyncStarted = millis();
        connected = true;
        lastHostMessage = millis();
        showStatus("Connected");
        lv_obj_set_style_bg_color(connectionLight, lv_palette_main(LV_PALETTE_GREEN), 0);
        lv_obj_set_style_bg_opa(connectionLight, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(connectionLight, 0, 0);
        return;
    }
    if (strncmp(line, "VERSION|", 8) == 0) {
        disconnect("Protocol mismatch");
        lastHello = millis();
        return;
    }
    // A heartbeat from a host that has not yet noticed a timeout can also wake us.
    if (!connected && strcmp(line, "PING") == 0) wakePanel();
    if (!connected) return;
    if (strcmp(line, "DISCONNECT") == 0) {
        disconnect("FreeCAD disconnected");
        return;
    }
    if (strcmp(line, "PING") == 0) {
        lastHostMessage = millis();
        Serial.println("PONG");
        return;
    }
    if (strncmp(line, "SCREEN|", 7) == 0) {
        Page next = Page::none;
        if (strcmp(line + 7, "MAIN") == 0) next = Page::main;
        if (strcmp(line + 7, "SKETCH") == 0) next = Page::sketch;
        if (next != Page::none && next != page) {
            lastHostMessage = millis();
            page = next;
            submenu = nullptr;
            showLayout();
        }
        return;
    }

    const bool states = strncmp(line, "STATE|", 6) == 0;
    const bool result = strncmp(line, "RESULT|", 7) == 0;
    if (strncmp(line, "RECEIVED|", 9) == 0 && pendingRequest != 0) {
        char *end;
        if (strtoul(line + 9, &end, 10) == pendingRequest && *end == '\0') {
            requestTime = millis();
            showStatus("Received");
        }
        return;
    }
    if (!states && !result) return;
    char *idStart = line + (states ? 6 : 7);
    char *end;
    const unsigned long id = strtoul(idStart, &end, 10);
    if (id == 0 || *end != '|') return;
    const char *value = end + 1;
    if (states && page != Page::none && id == generation &&
        strlen(value) == watchCount && strspn(value, "012") == watchCount) {
        for (size_t i = 0; i < watchCount; ++i) watched[i].state = value[i];
        haveStates = true;
        applyStates();
    }
    if (result && id == pendingRequest) {
        pendingRequest = 0;
        const char *message = "Failed";
        if (strcmp(value, "OK") == 0) message = "Command sent";
        if (strcmp(value, "UNAVAILABLE") == 0) message = "Unavailable";
        if (strcmp(value, "STALE_SCREEN") == 0) message = "Screen changed";
        showStatus(message);
    }
}

/**
 * @brief Drain available serial bytes and deliver complete frames.
 * Preserve partial input between calls, skip carriage returns, and discard
 * oversized frames through their next newline.
 */
void readSerial()
{
    static char line[128];
    static size_t length = 0;
    static bool overflow = false;
    while (Serial.available()) {
        const int byte = Serial.read();
        if (byte < 0) break;
        if (byte == '\n') {
            if (!overflow) {
                line[length] = '\0';
                receive(line);
            }
            length = 0;
            overflow = false;
        } else if (byte != '\r') {
            if (length < sizeof(line) - 1) line[length++] = static_cast<char>(byte);
            else overflow = true;
        }
    }
}

/**
 * @brief Interpret a press, short click, or long press on a grid button.
 * @param event LVGL event with the button's state in its user data.
 * A hold opens the local selector when available. A short click can go Back
 * or send a RUN request. Ignore stale presses and gate command dispatch on
 * availability and an idle request slot.
 */
void onButtonEvent(lv_event_t *event)
{
    auto *button = static_cast<Button *>(lv_event_get_user_data(event));
    const auto code = lv_event_get_code(event);
    if (code == LV_EVENT_PRESSED) {
        button->pressedGeneration = generation;
        button->held = false;
        return;
    }
    if (page == Page::none || button->pressedGeneration != generation) return;
    const MenuEntry *entry = entryAt(button - buttons);
    if (entry == nullptr || entry->label == nullptr) return;

    // Holding opens a local submenu and consumes the press.
    if (code == LV_EVENT_LONG_PRESSED) {
        button->held = true;
        if (canHold(*entry)) {
            submenu = entry;
            showLayout();
        }
        return;
    }
    if (button->held) return;
    if (entry == &back) {
        submenu = nullptr;
        showLayout();
        return;
    }
    if (pendingRequest != 0 || commandState(entry->command) == '0') return;
    if (++requestId == 0) ++requestId;
    pendingRequest = requestId;
    requestTime = millis();
    Serial.printf("RUN|%lu|%s|%s\n", requestId, pageName(), entry->command);
    showStatus("Sending...");
    if (submenu != nullptr) {
        submenu = nullptr;
        showLayout();
    }
}
}  // namespace

/**
 * @brief Initialize USB serial, the display, and the 12 LVGL buttons.
 * Begin on the Waiting for FreeCAD screen with command controls hidden.
 */
void setup()
{
    Serial.begin(115200);
    screen.init();
    lv_obj_t *surface = lv_scr_act();
    lv_obj_clear_flag(surface, LV_OBJ_FLAG_SCROLLABLE);
    header = lv_label_create(surface);
    lv_obj_set_style_text_font(header, &header_bold, 0);
    lv_label_set_text(header, "FreeCAD");
    lv_obj_align(header, LV_ALIGN_TOP_LEFT, 12, 6);
    lv_obj_update_layout(header);
    screenName = lv_label_create(surface);
    lv_obj_set_style_text_font(screenName, &header_italic, 0);
    lv_obj_align_to(screenName, header, LV_ALIGN_OUT_RIGHT_BOTTOM, 12, -3);
    offlineMessage = lv_label_create(surface);
    lv_obj_set_width(offlineMessage, 448);
    lv_obj_set_style_text_align(offlineMessage, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(offlineMessage, &header_bold, 0);
    lv_obj_center(offlineMessage);
    status = lv_label_create(surface);
    lv_obj_align(status, LV_ALIGN_TOP_RIGHT, -31, 14);
    connectionLight = lv_obj_create(surface);
    lv_obj_set_size(connectionLight, 9, 9);
    lv_obj_set_style_radius(connectionLight, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_color(connectionLight, lv_palette_main(LV_PALETTE_GREY), 0);
    lv_obj_set_style_border_opa(connectionLight, LV_OPA_COVER, 0);
    lv_obj_clear_flag(connectionLight, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(connectionLight, LV_ALIGN_TOP_RIGHT, -15, 18);

    for (size_t i = 0; i < slots; ++i) {
        auto &button = buttons[i];
        button.widget = lv_btn_create(surface);
        lv_obj_set_size(button.widget, width, height);
        lv_obj_set_pos(button.widget, 12 + i % 4 * (width + 8), 48 + i / 4 * (height + 8));
        lv_obj_add_event_cb(button.widget, onButtonEvent, LV_EVENT_PRESSED, &button);
        lv_obj_add_event_cb(button.widget, onButtonEvent, LV_EVENT_SHORT_CLICKED, &button);
        lv_obj_add_event_cb(button.widget, onButtonEvent, LV_EVENT_LONG_PRESSED, &button);

        button.icon = lv_img_create(button.widget);
        button.label = lv_label_create(button.widget);
        lv_obj_set_width(button.label, width - 12);
        lv_label_set_long_mode(button.label, LV_LABEL_LONG_WRAP);
        lv_obj_set_style_text_align(button.label, LV_TEXT_ALIGN_CENTER, 0);

        button.submenuDots = lv_label_create(button.widget);
        lv_label_set_text(button.submenuDots, "...");
        lv_obj_align(button.submenuDots, LV_ALIGN_TOP_RIGHT, 3, -6);
        lv_obj_clear_flag(button.submenuDots, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(button.submenuDots, LV_OBJ_FLAG_HIDDEN);
    }
    disconnectedAt = millis();
    disconnect("Waiting for FreeCAD");
}

/**
 * @brief Service touch wake, serial frames, and firmware timers.
 * Refresh LVGL when awake. In standby, continue polling for a wake touch
 * and for traffic from the host.
 */
void loop()
{
    if (standby && screen.detectWakeTouch()) wakePanel();
    readSerial();
    const auto now = millis();
    if (connected && now - lastHostMessage >= heartbeatTimeout) {
        disconnect("FreeCAD disconnected");
    } else if (connected && !haveStates && now - layoutSyncStarted >= layoutSyncTimeout) {
        // Heartbeats can succeed even when the screen or its state reply was lost.
        // A fresh HELLO makes the host resend the screen and rebuild the watch.
        disconnect("Waiting for FreeCAD");
    }
    if (!connected && millis() - lastHello >= 1000) {
        Serial.printf("HELLO|%s\n", version);
        lastHello = millis();
    }
    if (page != Page::none && !haveStates && millis() - lastWatch >= 500) sendWatch();
    if (pendingRequest != 0 && millis() - requestTime >= commandTimeout) {
        pendingRequest = 0;
        showStatus("No reply");
    }
    if (statusVisible && millis() - statusTime >= statusLifetime) showStatus();

    if (!connected && !standby && millis() - disconnectedAt >= standbyDelay) {
        // Hardware sleep gates the native USB clocks. Keep serial alive while the
        // backlight, display updates and full-speed CPU clock are idle.
        standby = true;
        screen.setBacklight(false);
        awakeCpuMhz = getCpuFrequencyMhz();
        if (awakeCpuMhz > standbyCpuMhz) setCpuFrequencyMhz(standbyCpuMhz);
    }
    if (!standby) screen.routine();
    delay(standby ? standbyPollDelay : 5);
}
