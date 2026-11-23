# C++ Discord 霰彈輪盤

可供自行架設的玩家對電腦 Bot 原始碼，使用 C++20 與 D++（DPP）；獨立遊戲引擎本身也可用 C++17。此專案是依玩法製作的文字版，不包含原作圖片、音效或程式碼。

## 功能與規則

- `/buckshot` 開始私人對局。所有操作透過訊息按鈕完成。
- 三局血量依序為 2、4、6；玩家任一局歸零即輸，連贏三局獲勝。
- 每次裝填 2–8 發；隨機排列，公布並追蹤剩餘實彈與空包彈數量。
- 朝自己打出空包彈可續回合；其他開槍通常交棒。新裝填由玩家先行。
- 第二局起，每次裝填雙方各隨機取得 2–5 個道具，持有上限 8。進入新局重置道具。
- 放大鏡查看目前子彈；啤酒退彈；手銬跳過對方一次行動；手鋸使目前實彈傷害變為 2；香菸回復 1 HP。
- 手鋸效果在目前子彈射出或退掉後消失。朝自己打出空包彈不消耗手銬。
- AI 只接收公開彈數、自己的情報與道具，無法讀取隱藏彈序。採保守規則策略，非原作 AI 的完全重現。
- 每人同時一場，新開會取代舊場；版本檢查與互斥鎖防止重複結算。
- 閒置 10 分鐘後無法繼續，過期紀錄在下次操作時清除。舊訊息不主動更新；按舊按鈕會提示失效。

這是記憶體儲存的初版：Bot 重啟會失去對局，尚未提供資料庫恢復、難度選項、排行榜或進階模式。戰局全為私人訊息，未提供公開觀戰。

## 建置

先安裝支援 C++20 的編譯器、CMake 3.20 以上與 DPP 開發套件。建置設定會先尋找 DPP CMake config，找不到時改找標頭與程式庫；請確保其動態程式庫可在執行時找到。

官方安裝文件：https://dpp.dev/installing.html
官方 CMake 文件：https://dpp.dev/buildcmake.html

在本資料夾執行：

```powershell
cmake -S . -B build -DCMAKE_PREFIX_PATH="C:/path/to/dpp/install"
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

只測試不依賴 DPP 的遊戲引擎：

```powershell
cmake -S . -B build-engine -DBUILD_DISCORD_BOT=OFF
cmake --build build-engine --config Release
ctest --test-dir build-engine -C Release --output-on-failure
```

也可直接使用 g++：

```powershell
g++ -std=c++17 -O2 -Wall -Wextra -pedantic tests.cpp -o engine_tests.exe
./engine_tests.exe
```

## Discord 設定與啟動

1. 到 Discord Developer Portal 建立應用程式及 Bot，取得 Bot token。
2. 透過 OAuth2 邀請至測試伺服器，scopes 選 `bot` 和 `applications.commands`，給予檢視頻道及傳送訊息權限。不需 Message Content Intent。
3. 在啟動 Bot 的終端機設定環境變數。不要把真實 token 寫進程式碼、版本庫或分享給他人。

```powershell
$env:DISCORD_TOKEN = "YOUR_BOT_TOKEN"
$env:DISCORD_GUILD_ID = "YOUR_TEST_SERVER_ID"
./build/Release/buckshot_bot.exe
```

單一組態產生器可能將執行檔放在 `build/buckshot_bot.exe`。Linux 可用 `export` 設定環境變數並執行 `./build/buckshot_bot`。

設定 `DISCORD_GUILD_ID` 會註冊伺服器指令供測試；未設定則註冊全域指令，顯示可能需要等待。切換前請移除先前範圍的同名指令，避免出現兩個 `/buckshot`。

Bot 上線後輸入 `/buckshot`。沒有另外的 `start` 子指令。

## 檔案與驗證範圍

- `game.hpp`：無 Discord 相依的引擎與 AI。
- `bot.cpp`：DPP 介面、私人戰局、按鈕路由、逾時與版本驗證。
- `tests.cpp`：3,000 場固定種子對戰，檢查血量、彈數、手銬、空包彈續回合、傷害加倍、全部五種道具、錯誤回合與結束狀態。

本交付環境已用 g++ 編譯並執行引擎測試；未安裝 DPP，也未提供 Discord token，因此 Discord adapter 的編譯、實際登入和按鈕互動仍需在部署環境驗證。測試不代表 AI 為最佳策略。
