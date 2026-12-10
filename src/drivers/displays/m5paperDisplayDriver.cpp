#include "displayDriver.h"

#ifdef M5PAPER_DISPLAY

#include <M5EPD.h>
#include "monitor.h"
#include "drivers/storage/storage.h"
#include "wManager.h"
#include "version.h"
#include <WiFi.h>

extern monitor_data mMonitor;
extern TSettings Settings;
extern pool_data pData;
extern DisplayDriver *currentDisplayDriver;

static M5EPD_Canvas canvas(&M5.EPD);
static bool hasChangedScreen = true;
static unsigned long lastDraw = 0;
static int partialCount = 0;
static const unsigned long DRAW_INTERVAL_MS = 10000;      // e-ink: refresh every 10s
static const int FULL_REFRESH_EVERY = 5;                 // periodic full refresh for contrast
static int lastRenderedScreen = -1;

static const int HR_HISTORY_MAX = 120; // ~20 min at 10s interval
static float hrHistory[HR_HISTORY_MAX];
static int hrHistoryCount = 0;
static int hrHistoryIndex = 0;

static void pushHashrateSample(float v) {
  if (v < 0) v = 0;
  hrHistory[hrHistoryIndex] = v;
  hrHistoryIndex = (hrHistoryIndex + 1) % HR_HISTORY_MAX;
  if (hrHistoryCount < HR_HISTORY_MAX) hrHistoryCount++;
}

static void fullRefresh()
{
  M5.EPD.Clear(true);
  partialCount = 0;
}

static void pushCanvas()
{
  // Use high-quality mode for contrast/readability on e-ink.
  if (partialCount <= 0 || partialCount >= FULL_REFRESH_EVERY) {
    canvas.pushCanvas(0, 0, UPDATE_MODE_GC16);
    partialCount = 0;
  } else {
    canvas.pushCanvas(0, 0, UPDATE_MODE_GC16);
  }
  partialCount++;
}

static String safeVal(const String &v)
{
  if (v.length() == 0) return "-";
  return v;
}

static void drawHeader(const char *title)
{
  canvas.setTextSize(2);
  canvas.setTextColor(0, 15);
  canvas.drawString(title, 10, 8);
  canvas.drawRightString(("NerdMiner " + String(AUTO_VERSION)).c_str(), 950, 8, 1);
  canvas.drawLine(0, 40, 960, 40, 0);
}

static void drawFooter(const mining_data &data)
{
  canvas.drawLine(0, 500, 960, 500, 0);
  canvas.setTextSize(2);
  String line1 = "Pool: " + Settings.PoolAddress + ":" + String(Settings.PoolPort);
  String line2 = "IP: " + WiFi.localIP().toString() + "  RSSI:" + String(WiFi.RSSI()) + "dBm  UTC:" + safeVal(data.currentTime);
  canvas.drawString(line1.c_str(), 10, 506);
  canvas.drawString(line2.c_str(), 10, 524);
}

static void drawHashrateGraph(int x, int y, int w, int h)
{
  canvas.drawRect(x, y, w, h, 0);
  canvas.setTextSize(1);
  canvas.drawString("Hashrate history (kH/s)", x + 4, y + 4);
  if (hrHistoryCount < 2) {
    canvas.setTextSize(2);
    canvas.drawString("Collecting hashrate data...", x + 12, y + h/2 - 8);
    return;
  }
  float maxV = 1.0f;
  for (int i = 0; i < hrHistoryCount; i++) {
    int idx = (hrHistoryIndex - hrHistoryCount + i + HR_HISTORY_MAX) % HR_HISTORY_MAX;
    if (hrHistory[idx] > maxV) maxV = hrHistory[idx];
  }
  if (maxV < 1.0f) maxV = 1.0f;

  // grid
  for (int g = 1; g < 4; g++) {
    int gy = y + 18 + ((h - 24) * g) / 4;
    for (int gx = x + 36; gx < x + w - 4; gx += 10) canvas.drawPixel(gx, gy, 8);
  }
  // y labels
  canvas.setTextSize(1);
  canvas.drawString(String((int)maxV).c_str(), x + 4, y + 18);
  canvas.drawString(String((int)(maxV/2)).c_str(), x + 4, y + 18 + (h-24)/2 - 4);
  canvas.drawString("0", x + 4, y + h - 14);

  int plotX = x + 34;
  int plotY = y + 18;
  int plotW = w - 40;
  int plotH = h - 24;
  int lastX = -1, lastY = -1;
  for (int i = 0; i < hrHistoryCount; i++) {
    int idx = (hrHistoryIndex - hrHistoryCount + i + HR_HISTORY_MAX) % HR_HISTORY_MAX;
    float v = hrHistory[idx];
    int px = plotX + (i * (plotW - 1)) / (HR_HISTORY_MAX - 1);
    int py = plotY + plotH - 1 - (int)((v / maxV) * (plotH - 2));
    if (py < plotY) py = plotY;
    if (py > plotY + plotH - 1) py = plotY + plotH - 1;
    if (lastX >= 0) {
      canvas.drawLine(lastX, lastY, px, py, 0);
      canvas.drawLine(lastX, lastY+1, px, py+1, 0);
    }
    lastX = px; lastY = py;
  }
  int lastIdx = (hrHistoryIndex - 1 + HR_HISTORY_MAX) % HR_HISTORY_MAX;
  canvas.setTextSize(2);
  canvas.drawRightString((String(hrHistory[lastIdx], 1) + " kH/s").c_str(), x + w - 6, y + 4, 1);
}

void m5paperDisplay_Init(void)
{
  Serial.println("M5Paper display driver initialized");
  M5.begin(false, false, true, true, false); // touch disabled, SD disabled, Serial enabled, EPD enabled
  M5.EPD.SetRotation(0); // landscape on this device (per user)
  M5.EPD.Clear(true);
  canvas.createCanvas(960, 540);
  canvas.setTextFont(2);
  canvas.setTextSize(2);
  canvas.setTextColor(0, 15);
  canvas.fillCanvas(15);
  drawHeader("M5Paper BTC Solo Lottery Miner");
  canvas.setTextSize(3);
  canvas.drawString("Initializing...", 10, 70);
  canvas.setTextSize(2);
  canvas.drawString("Connect to NerdMiner AP to configure WiFi and wallet (captive portal).", 10, 120);
  canvas.drawString("Preset pool: pool.nerdminers.org:3333", 10, 150);
  canvas.drawString("Mode: solo lottery miner (educational / not profitable).", 10, 180);
  canvas.drawString("Controls: dial left/right = switch screen, push = full refresh.", 10, 210);
  pushCanvas();
  hasChangedScreen = true;
}

void m5paperDisplay_AlternateScreenState(void)
{
  Serial.println("M5Paper: alternate screen state (full refresh)");
  fullRefresh();
  hasChangedScreen = true;
}

void m5paperDisplay_AlternateRotation(void)
{
  // Toggle landscape orientations.
  static bool rot = false;
  rot = !rot;
  M5.EPD.SetRotation(rot ? 2 : 0);
  fullRefresh();
  hasChangedScreen = true;
}

void m5paperDisplay_MinerScreen(unsigned long mElapsed)
{
  int curScreen = currentDisplayDriver ? currentDisplayDriver->current_cyclic_screen : -1;
  bool screenChanged = (curScreen != lastRenderedScreen);
  if (screenChanged) hasChangedScreen = true;
  if (!hasChangedScreen && (millis() - lastDraw < DRAW_INTERVAL_MS)) return;
  lastDraw = millis();
  lastRenderedScreen = curScreen;

  mining_data data = getMiningData(mElapsed);
  clock_data cdata = getClockData(mElapsed);
  coin_data coin = getCoinData(mElapsed);
  pushHashrateSample(data.currentHashRate.toFloat());

  canvas.fillCanvas(15);
  drawHeader("Info Screen - BTC Solo Lottery Miner");

  // Left column
  canvas.setTextSize(2);
  canvas.drawString("MINING", 10, 48);
  canvas.drawString(("Status: " + String(WiFi.status() == WL_CONNECTED ? "Mining/Connected" : "No WiFi - setup AP")).c_str(), 260, 48);
  canvas.drawLine(10, 70, 470, 70, 0);

  canvas.drawString("Hashrate", 10, 78);
  canvas.setTextSize(4);
  canvas.drawString((safeVal(data.currentHashRate) + " kH/s").c_str(), 10, 100);
  canvas.setTextSize(2);
  canvas.drawString(("Total: " + safeVal(data.totalMHashes) + " MH (" + safeVal(data.totalKHashes) + " kH)").c_str(), 10, 150);
  canvas.drawString(("Uptime: " + safeVal(data.timeMining)).c_str(), 10, 176);
  canvas.drawString(("Templates: " + safeVal(data.templates) + "  Shares32: " + safeVal(data.completedShares)).c_str(), 10, 202);
  canvas.drawString(("Best diff: " + safeVal(data.bestDiff)).c_str(), 10, 228);
  canvas.drawString(("Valid blocks: " + safeVal(data.valids) + "  Temp: " + safeVal(data.temp) + "C").c_str(), 10, 254);

  canvas.drawLine(10, 286, 470, 286, 0);
  canvas.drawString("NETWORK / MARKET", 10, 294);
  canvas.drawString(("BTC: " + safeVal(cdata.btcPrice)).c_str(), 10, 322);
  canvas.drawString(("Height: " + safeVal(cdata.blockHeight) + "  Fee30m: " + safeVal(coin.halfHourFee) + " sat/vB").c_str(), 10, 348);
  canvas.drawString(("Net diff: " + safeVal(coin.netwrokDifficulty)).c_str(), 10, 374);
  canvas.drawString(("Global: " + safeVal(coin.globalHashRate)).c_str(), 10, 400);
  canvas.drawString(("Halving: " + String(coin.progressPercent, 2) + "% (" + safeVal(coin.remainingBlocks) + " blks)").c_str(), 10, 426);

  // Right column
  canvas.drawLine(490, 48, 490, 496, 0);
  canvas.setTextSize(2);
  canvas.drawString("DEVICE / POOL", 500, 48);
  canvas.drawLine(500, 70, 950, 70, 0);
  String wallet = String(Settings.BtcWallet);
  if (wallet.length() > 30) wallet = wallet.substring(0, 30) + "...";
  canvas.drawString(("Wallet: " + wallet).c_str(), 500, 86);
  canvas.drawString(("Pool: " + Settings.PoolAddress + ":" + String(Settings.PoolPort)).c_str(), 500, 112);
  canvas.drawString(("Workers: " + String(pData.workersCount) + "  Pool hash: " + safeVal(pData.workersHash)).c_str(), 500, 138);
  canvas.drawString(("Pool best: " + safeVal(pData.bestDifficulty)).c_str(), 500, 164);
  canvas.drawString(("WiFi: " + String(WiFi.status() == WL_CONNECTED ? "connected" : "not connected") + "  RSSI: " + String(WiFi.RSSI()) + " dBm").c_str(), 500, 190);
  canvas.drawString(("Heap: " + String(ESP.getFreeHeap() / 1024) + " kB  PSRAM: " + String(ESP.getFreePsram() / 1024) + " kB").c_str(), 500, 216);
  canvas.drawString(("Board: M5Paper ESP32 (e-ink)  " + safeVal(data.currentTime) + " UTC").c_str(), 500, 242);

  canvas.drawLine(500, 274, 950, 274, 0);
  canvas.drawString("CONTROLS", 500, 282);
  canvas.drawString("Dial left/right: Info <-> Hash Graph", 500, 310);
  canvas.drawString("Push button: force full refresh", 500, 336);
  canvas.drawString("WiFi/Wallet: setup portal (AP)", 500, 362);
  canvas.drawString("Solo lottery mining - no profit expected", 500, 400);

  drawFooter(data);
  pushCanvas();
  hasChangedScreen = false;
}

void m5paperDisplay_HashGraphScreen(unsigned long mElapsed)
{
  int curScreen = currentDisplayDriver ? currentDisplayDriver->current_cyclic_screen : -1;
  bool screenChanged = (curScreen != lastRenderedScreen);
  if (screenChanged) hasChangedScreen = true;
  if (!hasChangedScreen && (millis() - lastDraw < DRAW_INTERVAL_MS)) return;
  lastDraw = millis();
  lastRenderedScreen = curScreen;

  mining_data data = getMiningData(mElapsed);
  pushHashrateSample(data.currentHashRate.toFloat());

  canvas.fillCanvas(15);
  drawHeader("Hash Graph Screen - BTC Solo Lottery Miner");

  canvas.setTextSize(2);
  canvas.drawString("Current hashrate", 10, 50);
  canvas.setTextSize(5);
  canvas.drawString((safeVal(data.currentHashRate) + " kH/s").c_str(), 10, 76);
  canvas.setTextSize(2);
  canvas.drawString(("Best diff: " + safeVal(data.bestDiff) + "   Shares32: " + safeVal(data.completedShares) + "   Valids: " + safeVal(data.valids)).c_str(), 10, 145);
  canvas.drawString(("Templates: " + safeVal(data.templates) + "   Uptime: " + safeVal(data.timeMining) + "   Temp: " + safeVal(data.temp) + "C").c_str(), 10, 171);
  canvas.drawString(("Total: " + safeVal(data.totalMHashes) + " MH   Pool: " + Settings.PoolAddress + ":" + String(Settings.PoolPort)).c_str(), 10, 197);

  drawHashrateGraph(10, 230, 940, 255);

  canvas.drawLine(10, 492, 950, 492, 0);
  canvas.drawString("Controls: dial left/right switch screen, push = full refresh", 10, 500);
  String wallet = String(Settings.BtcWallet);
  if (wallet.length() > 34) wallet = wallet.substring(0, 34) + "...";
  canvas.drawRightString(("Wallet: " + wallet).c_str(), 950, 500, 1);

  // footer area already used; keep compact
  canvas.setTextSize(2);
  canvas.drawString(("IP: " + WiFi.localIP().toString() + "  RSSI:" + String(WiFi.RSSI()) + "dBm  UTC:" + safeVal(data.currentTime)).c_str(), 10, 522);
  pushCanvas();
  hasChangedScreen = false;
}

void m5paperDisplay_LoadingScreen(void)
{
  Serial.println("M5Paper loading screen");
  canvas.fillCanvas(15);
  drawHeader("M5Paper NerdMiner");
  canvas.setTextSize(3);
  canvas.drawString("Starting...", 10, 90);
  canvas.setTextSize(2);
  canvas.drawString("Booting Bitcoin solo lottery miner.", 10, 140);
  canvas.drawString("Pool preset: pool.nerdminers.org:3333", 10, 170);
  canvas.drawString("WiFi and wallet set via setup portal.", 10, 200);
  canvas.drawString("Dial left/right: switch screens. Push: full refresh.", 10, 230);
  pushCanvas();
  hasChangedScreen = true;
}

void m5paperDisplay_SetupScreen(void)
{
  Serial.println("M5Paper setup screen");
  canvas.fillCanvas(15);
  drawHeader("Setup / WiFi Config");
  canvas.setTextSize(3);
  canvas.drawString("WiFi configuration mode", 10, 90);
  canvas.setTextSize(2);
  canvas.drawString("1. Connect phone/PC to NerdMiner AP.", 10, 150);
  canvas.drawString("2. Open captive portal (or 192.168.4.1).", 10, 180);
  canvas.drawString("3. Enter WiFi, BTC wallet, pool, timezone.", 10, 210);
  canvas.drawString("4. Save and wait for reboot/connect.", 10, 240);
  canvas.drawString("Preset pool: pool.nerdminers.org  Port: 3333", 10, 290);
  canvas.drawString("Wallet and WiFi are user-configurable.", 10, 320);
  pushCanvas();
  hasChangedScreen = true;
}

void m5paperDisplay_AnimateCurrentScreen(unsigned long frame)
{
  // No animation on e-ink.
}

void m5paperDisplay_DoLedStuff(unsigned long frame)
{
  // No LED on M5Paper.
}

CyclicScreenFunction m5paperDisplayCyclicScreens[] = {
    m5paperDisplay_MinerScreen,
    m5paperDisplay_HashGraphScreen
};

DisplayDriver m5paperDisplayDriver = {
    m5paperDisplay_Init,
    m5paperDisplay_AlternateScreenState,
    m5paperDisplay_AlternateRotation,
    m5paperDisplay_LoadingScreen,
    m5paperDisplay_SetupScreen,
    m5paperDisplayCyclicScreens,
    m5paperDisplay_AnimateCurrentScreen,
    m5paperDisplay_DoLedStuff,
    SCREENS_ARRAY_SIZE(m5paperDisplayCyclicScreens),
    0,
    960,
    540,
};

#endif
