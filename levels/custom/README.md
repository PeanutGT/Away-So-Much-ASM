# levels/custom/：自訂關卡

把關卡檔（格式見 [levels/README.md](../README.md)）放進這個資料夾，遊戲就讀得到，不用改 `series.txt` 或 `map.txt`：

- 選關畫面左上角三條槓 → **Custom Levels**，點一下就能玩。
- 編號 `C1`、`C2`…（照檔名排序），存檔在 `saves/custom/<名稱>.asm`。
- 所有故事關卡開放過的指令都能用；`new:` 只是讓關卡簡報介紹它。
- 不在世界地圖上，不算總星數，也不影響結局。
- 檔案有錯：其他關卡照常，錯誤訊息顯示在 Custom Levels 清單下面。

`max-finder.txt` 是範例，複製一份改名字、改地圖和測資就是新關卡。
要給別人玩：把 `.txt` 傳給對方，放進他的 `levels/custom/`。
想讓 `CoreTest --all` 檢查解答，就在 `solutions/custom/<名稱>.asm` 放一份。
