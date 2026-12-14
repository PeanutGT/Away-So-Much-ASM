# Release 說明

每個版本一個檔案，檔名就是 tag：`AwaySoMuch-beta.v.2.md`。

推 tag 之前先把說明寫好、合進 main，`.github/workflows/release.yml` 建立 Release 時會用它當內容；
沒有這個檔案的話，GitHub 會自動從 PR 標題產生一份。

## 發布流程

```powershell
# 1. 寫好 docs/release-notes/AwaySoMuch-beta.v.2.md，合進 main
git switch main
git pull
# 2. 在 main 上打 tag 並推上去
git tag AwaySoMuch-beta.v.2
git push origin AwaySoMuch-beta.v.2
# 3. GitHub Actions 的 Release workflow 會建置、跑全部測試、打包 zip、建立 Release
```

- tag 名稱有 `alpha` → Pre-release；其他 → Latest
- 測試沒過就不會發布，到 Actions 分頁看是哪裡壞了
- 想在本機自己打包：`.\build.ps1 -Release` 之後 `.\scripts\package.ps1 -Version AwaySoMuch-beta.v.2`，zip 在 `dist\`

## 說明的格式

照之前的版本：一句話摘要 → 下載與執行 → 跟上一版比 → 升級方式 → 已知問題。用繁體中文。
