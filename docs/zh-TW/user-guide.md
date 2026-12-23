# ARCO 韌體使用說明

本說明適用於想安裝本 repository 所建置韌體的 ARCO 使用者。安裝方式與官方韌體相同，透過 USB 隨身碟更新。

> **開始之前**
> - 機器必須是原廠 ARCO 系統（任何官方韌體版本皆可），USB 更新由系統內的服務執行。
> - 更新過程中不可拔插隨身碟或關機。
> - 本韌體等同官方 **V1.9.7**。機器若已是 V1.9.8 或 V1.9.9，安裝後等於降版。
> - 若要回到官方韌體，用同樣方式安裝官方更新包即可（最新為 V1.9.9）。

## 1. 取得更新檔

擇一：

- **下載**：到 [Actions 頁面](https://github.com/phrozen3d/Phrozen_ARCO/actions) 下載最新成功執行的 `arco-firmware-…` 檔案，或 [Releases](https://github.com/phrozen3d/Phrozen_ARCO/releases) 發布的檔案。解壓後使用其中的 `usb/phrozen_dev` 資料夾。
- **自行建置**（需要 Docker，見 [building.md](../building.md)）：

  ```sh
  scripts/build-all.sh
  scripts/package-usb-update.sh
  ```

  資料夾會產生在 `out/usb/phrozen_dev/`。

資料夾內容：

| 檔案 | 用途 |
| --- | --- |
| `phrozen_dev.zip` | Klipper 外掛、螢幕主控程式（`voronFDM`）、更新服務（`ota_control`） |
| `printer.cfg`、`printer_MCU.cfg`、`printer_gcode_macro.cfg` | V1.9.7 設定檔參考副本（V1.9.9 未變更）。更新**不會**覆蓋機器上的設定 |
| `SHA256SUMS` | 上列檔案的校驗碼 |

觸控螢幕韌體（`FW_Arco-HMI_H11I11_V25098_TJC.tft`）需要 Windows 版 TJC 編輯器才能編譯，因此不會自動產生。只有 V1.9.7 以前的機器才需要更新螢幕（V1.9.7 與 V1.9.9 的螢幕版本同為 V25098）：請使用官方 V1.9.7 或 V1.9.9 更新包內的 `.tft`，並以 `--hmi <檔案>` 交給打包腳本。

## 2. 用 USB 隨身碟安裝

1. 將整個 `phrozen_dev` 資料夾複製到隨身碟**根目錄**。
2. 將隨身碟插入機器，約 3～5 秒後主畫面右上角出現 USB 圖示。
3. 進入**設定**，點**更新**，再點彈窗右側的更新按鈕；或直接重新開機，在跳出的更新彈窗點**更新**。
4. 更新約需 3～5 分鐘，完成後手動重新開機。
5. 重新開機後，在**設定**點**校準**，依序執行**自動調平**與**共振補償**（無先後順序要求），完成後即可使用。

## 3. 確認安裝結果

- 開機進入主畫面，並顯示熱床與噴頭溫度。
- 韌體版本顯示為 `1.9.7-oss`。
- 在同一網路的瀏覽器開啟 `http://<機器 IP>/` 可看到 Fluidd。
- 試印一個小模型，機器內附 `FDM_TEST.gcode` 可用。

若螢幕停在開機畫面或顯示連線錯誤，請用 USB 重新安裝官方更新包，並在 [Issues](https://github.com/phrozen3d/Phrozen_ARCO/issues) 回報，附上 `klippy.log`（Fluidd → Configuration → logs）。

## 4. 線上更新

觸控螢幕的線上更新會連到 Phrozen 更新伺服器，需要裝置憑證。官方韌體將憑證內建在程式中；本 repository 建置的韌體則改為從機器上的檔案讀取（見 [ota/README.md](../../ota/README.md)），而原廠機器上沒有這些檔案。**因此安裝本 repository 的韌體後，線上更新會停用**，列印與 USB 更新不受影響。請改用 USB 更新，或重新安裝官方韌體以恢復線上更新。

## 5. 進階：設定檔與 MCU 韌體

- **機器設定**位於機器上的 `printer_data/config/`，可在 Fluidd 中編輯。`printer_MCU.cfg` 內有你這台主板的 USB ID，請保留自己的版本；本 repository 中的是佔位字串。
- **主板 MCU（Klipper）**：只有在 Klipper 回報 MCU 版本不符時才需要更新。建置 `out/klipper-skipr.bin` 後依 [building.md](../building.md#mainboard-mcu) 燒錄。
- **調平板**：一般不需要更新。燒錄需要 ST-Link 或 J-Link 燒錄器並拆開機器，見 [building.md](../building.md#leveling-board)。

## 6. 售後支援：匯出診斷資料

聯絡 Phrozen 客服或回報 Issue 時，請附上診斷資料：

1. 插入有剩餘空間的 USB 隨身碟。
2. 在觸控螢幕上點 **Error Log**，等待出現「Error log has been exported to the USB.」。
3. 隨身碟中會有 `klippy.log`，以及資料夾 `phrozen_diag_<日期>-<時間>/`，內含機器日誌、設定檔（`*.cfg`，含機器保留的先前版本）與韌體版本資訊。資料夾內的 `manifest.txt` 列出所有檔案。

匯出內容不含 Wi-Fi 設定與裝置憑證，也不會透過網路傳送。公開張貼前請先檢查檔案內容。

客服通常會請你先重新安裝官方韌體，確認問題是否仍在。若換回官方韌體後問題消失，重新安裝本身就是解決方法。
