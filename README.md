# 剪影對決 Silhouette Duel

手機操控的 2D 剪影格鬥遊戲，AOOP 期末專題（第 3 組）。

## 簡介

- **單人對戰電腦 AI**：闖關模式依序挑戰攻擊型、防守型、反擊型三名 AI 對手。
- **手機當手把**：掃描遊戲畫面上的 QR Code，用手機瀏覽器開啟網頁手把（虛擬搖桿＋拳、腳、格擋），透過 WebSocket 即時操控；也支援鍵盤。
- **氣力與破綻**：攻擊、衝刺、格擋都會消耗氣力，氣力歸零就會出現破綻；在被打中前 0.1 秒內格擋可完全抵銷傷害（Perfect Guard）。
- **打擊感**：Hit Stop、擊退與硬直、畫面震動、粒子特效與音效。
- **延伸目標**：兩支手機連線的雙人對戰。

## 技術

- C++17、SFML 3
- Crow（WebSocket 伺服器）、nlohmann/json
- 手機手把：HTML / CSS / JavaScript
- 建置：CMake + Visual Studio 2022

## 系統架構

![系統模組關係圖](docs/diagrams/module_diagram.png)

![核心類別圖](docs/diagrams/class_diagram.png)

![Fighter 狀態轉移圖](docs/diagrams/state_diagram.png)

## 組員

| 成員 | 負責階段 |
|---|---|
| 李允翔 | 第一階段：核心架構與可遊玩版本 |
| 鄭宇辰 | 第二階段：動畫、特效與介面 |
| 黃雋諺 | 第三階段：平衡、測試與成果 |
