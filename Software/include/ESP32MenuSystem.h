// ************************************************************
// ESP32 Internet Radio
//
// Copyright (c) 2025-2026 Ian Sparkes. All rights reserved.
// Non-commercial use with attribution - see LICENSE at the repository root.
// Links against third-party components distributed under their own licenses,
// some of them GPL-3.0; see clause 6 of LICENSE.
// ************************************************************

/*
 * ESP32MenuSystem.h
 * 
 * A comprehensive menu system library for ESP32 with rotary encoder and OLED display
 * Supports hierarchical menus, multiple display modes, and interrupt-driven input
 * 
 * Author: Ian
 * Display: SH1106 or SSD1306 OLED 128x64 I2C - see MenuDisplay.h
 * Input: Rotary Encoder + 2 Buttons (Confirm, Back)
 */

 #ifndef ESP32_MENU_SYSTEM_H
 #define ESP32_MENU_SYSTEM_H
 
 #include <Arduino.h>
 #include <Wire.h>
 #include <Adafruit_GFX.h>
 #include "MenuDisplay.h"
 #include "DebugManager.h"
 
 // ---------------------------------------------------------------------------
 // Flash message bounds
 //
 // renderFlashMessage() sizes its box from the text it is given, so the text is
 // what has to be bounded. Too many lines and the box is taller than the panel,
 // at which point (screenHeight - boxH) / 2 underflows its unsigned type and
 // the message is drawn off screen entirely.
 //
 // These derive the most text that can actually be shown on the panel, and the
 // message buffer is sized to match. The asserts below then fail the build if
 // that relationship is ever broken - most likely by someone enlarging the
 // buffer, which is exactly the change that would silently start producing
 // messages too long to draw.
 //
 // The renderers throughout this file are laid out for a 128x64 panel. Override
 // these from the build flags if that ever changes.
 // ---------------------------------------------------------------------------
 #ifndef MENU_PANEL_WIDTH
 #define MENU_PANEL_WIDTH 128
 #endif
 #ifndef MENU_PANEL_HEIGHT
 #define MENU_PANEL_HEIGHT 64
 #endif

 #define MENU_FLASH_CHAR_WIDTH   6   // glyph cell width at text size 1
 #define MENU_FLASH_LINE_HEIGHT 10   // line pitch used by renderFlashMessage()
 #define MENU_FLASH_BOX_CHROME  16   // box border and padding, both edges together

 // The most characters that fit across the panel, and the most lines that fit
 // down it once the box border is allowed for.
 #define MENU_FLASH_MAX_COLS  (MENU_PANEL_WIDTH / MENU_FLASH_CHAR_WIDTH)
 #define MENU_FLASH_MAX_LINES ((MENU_PANEL_HEIGHT - MENU_FLASH_BOX_CHROME) / MENU_FLASH_LINE_HEIGHT)

 // Full lines, the newline separating each, and the terminator
 #define MENU_FLASH_MESSAGE_LEN \
   ((MENU_FLASH_MAX_LINES * MENU_FLASH_MAX_COLS) + (MENU_FLASH_MAX_LINES - 1) + 1)

 static_assert(MENU_FLASH_MAX_LINES >= 1,
               "Panel is too short to draw a flash message box at all");

 static_assert(MENU_FLASH_MAX_LINES * MENU_FLASH_LINE_HEIGHT + MENU_FLASH_BOX_CHROME
                   <= MENU_PANEL_HEIGHT,
               "A full flash message would be taller than the panel - shorten the "
               "buffer, the line height or the box chrome");

 static_assert(MENU_FLASH_MAX_COLS * MENU_FLASH_CHAR_WIDTH <= MENU_PANEL_WIDTH,
               "A full flash message line would be wider than the panel");

 static_assert(MENU_FLASH_MESSAGE_LEN <= 255,
               "Flash message must stay within the uint8_t arithmetic used by "
               "renderFlashMessage()");

 // Menu item types
 enum MenuItemType {
   MENU_ITEM_SUBMENU,
   MENU_ITEM_ACTION,
   MENU_ITEM_NUMERIC_VALUE,
   MENU_ITEM_STRING_VALUE,
   MENU_ITEM_EITHER_OR,
   MENU_ITEM_INFO
 };
 
 // Display modes
 enum DisplayMode {
   MODE_STATUS_SCREEN,
   MODE_MENU_NAVIGATION,
   MODE_NUMERIC_VALUE,
   MODE_STRING_COMPOSITION,
   MODE_EITHER_OR,
   MODE_FLASH_MESSAGE
 };
 
 // Button event types
 enum ButtonEvent {
   BTN_NONE,
   BTN_CONFIRM_CLICK,
   BTN_BACK_CLICK,
   BTN_ENCODER_CLICK,
   BTN_CONFIRM_LONG,
   BTN_BACK_LONG
 };
 
 // Forward declarations
 class MenuItem;
 class MenuSystem;
 
 // Callback function types
 typedef void (*ActionCallback)(void);
 typedef void (*ValueCallback)(int value);
 typedef void (*StringCallback)(const char* value);
 typedef void (*StatusRenderCallback)(MenuDisplay* display, uint8_t width, uint8_t height);
 typedef bool (*StatusInputCallback)(ButtonEvent event);  // Return true to consume event
 typedef void (*StatusEncoderCallback)(int delta);  // Called on encoder rotation in status screen
 
 // Status screen data structure
 struct StatusData {
   bool wifiConnected;
   char ipAddress[16];
 };
 
 // Menu Item class
 class MenuItem {
 public:
   char label[21];
   MenuItemType type;
   MenuItem* parent;
   MenuItem* child;  // For submenus
   MenuItem* next;   // Linked list
   
   // Type-specific data
   union {
     ActionCallback actionCallback;
     struct {
       int* valuePtr;
       int minValue;
       int maxValue;
       int step;
       const char* unit;
       ActionCallback onSave;  // Optional callback when value is saved
     } numericData;
     struct {
       char* buffer;
       uint8_t maxLength;
       const char* charset;
       ActionCallback onSave;  // Optional callback when value is saved
     } stringData;
     struct {
       bool* valuePtr;
       const char* option1;
       const char* option2;
       ActionCallback onSave;  // Optional callback when value is saved
     } eitherOrData;
   } data;
   
   MenuItem(const char* lbl, MenuItemType t) : type(t), parent(NULL), child(NULL), next(NULL) {
     strncpy(label, lbl, 20);
     label[20] = '\0';
   }
 };
 
 // Menu System class
 class MenuSystem {
 private:
   // Display
   MenuDisplay* display;
   uint8_t screenWidth;
   uint8_t screenHeight;

   // Shadow copy of the last frame actually sent to the panel. update() renders
   // every loop, but the I2C transfer is skipped unless the pixels changed -
   // continuous I2C traffic couples audible interference into the I2S audio.
   uint8_t* lastFrame;
   size_t   lastFrameSize;

   // Send the rendered frame buffer to the panel only if it differs from the
   // last one sent. Returns true if a transfer took place.
   bool pushIfChanged();
   
   // Input pins
   uint8_t encoderClkPin;
   uint8_t encoderDtPin;
   uint8_t encoderSwPin;
   uint8_t confirmPin;
   uint8_t backPin;
   
   // Menu state
   MenuItem* rootMenu;
   MenuItem* currentMenu;
   MenuItem* selectedItem;
   uint8_t selectedIndex;
   uint8_t scrollOffset;
   uint8_t visibleItems;
   DisplayMode currentMode;
   
   // Numeric value editing state
   int editingValue = 0;
   int editingMin = 0;
   int editingMax = 0;
   int editingStep = 1;
   
   // String editing state. The pointers start null so that they are never
   // read as garbage by anything that runs before the first string edit.
   char* editingBuffer = nullptr;
   uint8_t editingMaxLen = 0;
   uint8_t editingCursorPos = 0;
   uint8_t editingCharIndex = 0;
   const char* editingCharset = nullptr;
   
   // Either-Or state
   bool editingEitherOr = false;
   MenuItem* tempEditItem = nullptr;  // Persistent storage for direct edit operations

   // Encoder state (volatile for ISR)
   volatile int encoderPosition;
   int lastEncoderPos = 0;  // For tracking encoder delta in update loop
   volatile unsigned long lastEncoderTime;
   volatile uint8_t lastEncoderState;
   volatile int encoderPulseCount;  // Count pulses for sensitivity adjustment
   
   // Button state (volatile for ISR)
   volatile bool confirmPressed;
   volatile bool backPressed;
   volatile bool encoderSwPressed;
   volatile unsigned long confirmPressTime;
   volatile unsigned long backPressTime;
   volatile unsigned long encoderSwPressTime;
   
   // Configuration
   const unsigned long debounceDelay = 50;
   const unsigned long longPressDelay = 500;
   const uint8_t encoderPulsesPerStep = 2;  // Require 2 pulses for 1 menu step
   bool enableMenuWraparound = false;  // Disable wraparound by default
   
   // Screen saver
   unsigned long screenSaverTimeout = 0;  // 0 = disabled
   unsigned long lastActivityTime = 0;
   bool screenSaverActive = false;
   
   // Status screen and menu timeout
   unsigned long menuTimeout = 10000;  // 10 seconds default
   unsigned long lastMenuActivity = 0;
   StatusData* statusData = NULL;
   StatusRenderCallback statusRenderCallback = NULL;
   StatusInputCallback statusInputCallback = NULL;
  StatusEncoderCallback statusEncoderCallback = NULL;

   // Splash state
   bool splashShown = false;

   // Flash message state
   char flashMessage[MENU_FLASH_MESSAGE_LEN];
   unsigned long flashMessageStart = 0;
   unsigned long flashMessageDuration = 0;
   DisplayMode flashPreviousMode = MODE_STATUS_SCREEN;

   // Private methods
   void updateEncoder();
   ButtonEvent checkButtons();
   void renderStatusScreen();
   void renderMenuNavigation();
   void renderNumericValue();
   void renderStringComposition();
   void renderEitherOr();
   void renderFlashMessage();
   void enterMenuItem(MenuItem* item);
   void exitCurrentMode();
   MenuItem* getItemAtIndex(uint8_t index);
   uint8_t getMenuItemCount(MenuItem* menu);
   
   // ISR handlers (must be static)
   static void IRAM_ATTR encoderISR();
   static void IRAM_ATTR confirmISR();
   static void IRAM_ATTR backISR();
   static void IRAM_ATTR encoderSwISR();
   static MenuSystem* instance; // For ISR access
   
 public:
   MenuSystem(uint8_t width = 128, uint8_t height = 64, int8_t resetPin = -1);
   ~MenuSystem();
   
   // Initialization
   void showSplash(uint8_t sdaPin, uint8_t sclPin);
   bool begin(uint8_t sdaPin, uint8_t sclPin,
              uint8_t encClk, uint8_t encDt,
              uint8_t btnConfirm, uint8_t btnBack,
              uint8_t encSw = 255);
   
   // Menu creation
   MenuItem* createMenu(const char* title);
   void setRootMenu(MenuItem* menu);
   
   // Add menu items
   MenuItem* addSubmenu(MenuItem* parent, const char* label, MenuItem* submenu);
   MenuItem* addAction(MenuItem* parent, const char* label, ActionCallback callback);
   MenuItem* addNumericValue(MenuItem* parent, const char* label, int* valuePtr,
                            int minVal, int maxVal, int step = 1, const char* unit = "",
                            ActionCallback onSave = NULL);
   MenuItem* addStringValue(MenuItem* parent, const char* label, char* buffer,
                           uint8_t maxLen, const char* charset = NULL,
                           ActionCallback onSave = NULL);
   MenuItem* addEitherOr(MenuItem* parent, const char* label, bool* valuePtr,
                        const char* opt1 = "YES", const char* opt2 = "NO",
                        ActionCallback onSave = NULL);
   MenuItem* addInfo(MenuItem* parent, const char* label);
   
   // Main loop
   void update();
   
   // Display control
   void setContrast(uint8_t contrast);
   void enableScreenSaver(unsigned long timeoutMs);
   void disableScreenSaver();
   void setMenuTimeout(unsigned long timeoutMs);
   
   // Status screen
   void setStatusData(StatusData* data);
   void setStatusRenderCallback(StatusRenderCallback callback);
   void setStatusInputCallback(StatusInputCallback callback);
   void setStatusEncoderCallback(StatusEncoderCallback callback);
   void showStatusScreen();
   void showMenu();
   
   // Direct editing (for status screen overlays)
   void enterEitherOrEdit(bool* valuePtr, const char* opt1, const char* opt2,
                         ActionCallback onConfirm = NULL, const char* label = "Select");

   // Flash message
   void showFlashMessage(const char* message, unsigned long durationMs = 2000);

   // Utility
   void navigateToMenu(MenuItem* menu);
   void clearMenuItems(MenuItem* menu);  // Free all children of a menu
   void resetActivity();  // Reset screen saver timer
   void resetMenuActivity();  // Reset menu timeout timer
   bool isBackButtonHeld() const;  // True while the back button is down
 };
 
 #endif // ESP32_MENU_SYSTEM_H