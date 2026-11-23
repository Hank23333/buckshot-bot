# Chromebook 建置

前提：裝置能開啟 Linux 開發環境。學校或公司管理的裝置可能禁止此功能。

1. 設定 → 關於 ChromeOS → 開發人員 → Linux 開發環境 → 設定。
2. 將專案 ZIP 放到「Linux 檔案」內。
3. 開啟 Linux 終端機，安裝工具：

```bash
sudo apt update
sudo apt install build-essential cmake unzip
unzip buckshot-cpp.zip
cd buckshot-cpp
```

先驗證不依賴 Discord 的引擎：

```bash
cmake -S . -B build-engine -DBUILD_DISCORD_BOT=OFF
cmake --build build-engine -j2
ctest --test-dir build-engine --output-on-failure
```

安裝 DPP 開發套件：依 https://dpp.dev/installing.html 和 https://dpp.dev/buildlinux.html 操作。先用以下指令檢查處理器架構及 Debian 版本，選擇相容的官方套件，或依官方文件從原始碼編譯：

```bash
uname -m
cat /etc/os-release
```

`x86_64` 使用相容的 amd64 套件；`aarch64` 使用相容的 arm64 套件。不要只按副檔名選包，還需符合 Debian 版本和相依需求。

安裝 DPP 後，回到專案目錄建置 Bot：

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j2
ctest --test-dir build --output-on-failure
```

若 DPP 裝在自訂路徑，於第一個指令加上 `-DCMAKE_PREFIX_PATH=/your/dpp/install`。

依 README 建立 Discord Bot 並邀請至伺服器後，啟動：

```bash
read -rsp 'Discord Bot token: ' DISCORD_TOKEN
echo
export DISCORD_TOKEN
export DISCORD_GUILD_ID='YOUR_TEST_SERVER_ID'
./build/buckshot_bot
```

token 輸入不會顯示，也不會寫入 shell 指令歷史。Discord 內輸入 `/buckshot` 即可開始。

這套建置流程依官方 Linux 文件整理，尚未在 Chromebook 或已安裝 DPP 的環境實測。Chromebook 適合開發與測試；若需要持續上線，需讓執行環境持續運作並保持網路連線。
