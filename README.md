# UEFI (Mu-Silicium) для LG G5 (h1, MSM8996)

Порт UEFI на базе [Project Silicium / Mu-Silicium](https://github.com/Project-Silicium/Mu-Silicium)
(коммит `6b3d90b7`, «Version 4.1») для LG G5 (H850 / H860 / …, Snapdragon 820).
Оверлей: в дерево Mu-Silicium копируются пакеты отсюда, само дерево не форкается.

## Что внутри

| Путь | Что это |
|---|---|
| `Silicon/Qualcomm/IstariPkg` | SoC-пакет MSM8996 («Istari» — кодовое имя Qualcomm): GIC-500, таймеры, PSCI, SEC-инициализация |
| `Platforms/LG/h1Pkg` | платформа G5: DSC/FDF, карта памяти, конфигурация Qualcomm, список DXE |
| `Acpi/` | ACPI для MSM8996: MADT (4 Kryo, GICv3), GTDT, FADT (HW-reduced, PSCI), минимальный DSDT |
| `tools/extract-xbl.py` | вынимает драйверы Qualcomm из XBL телефона в `Binaries/h1` |
| `tools/fvdump.py` | просмотр/распаковка UEFI-томов (LZMA, вложенные FV) |
| `tools/gen-acpi.py` | генератор MADT/GTDT/FADT |
| `Resources/` | `h1.toml` (адреса boot.img, FD) и заглушка DTB для aboot |
| `patches/` | две правки из порта G0245D (image_size в BootShim, символы трассировки в Mu_Basecore) |

## Откуда драйверы

В XBL MSM8996 лежит собственный AArch64-UEFI Qualcomm с полным набором DXE: `UFSDxe`, `ClockDxe`,
`PmicDxe`, `SPMI`, `ButtonsDxe`, `UsbfnDwc3Dxe`, `TzDxe`, `RngDxe` и т.д., плюс `uefiplat.cfg`
(в нём `OsTypeString = "WP"` — это та же Windows-ветка BSP, что у Windows-телефонов на 8996).
Драйверы проприетарные, поэтому в репозиторий не кладутся: `extract-xbl.py` собирает
`Binaries/h1` из дампа XBL вашего же телефона.

## Сборка

```bash
python3 -m venv ../.venv && ../.venv/bin/pip install -r ../Mu-Silicium/pip-requirements.txt
XBL=~/Загрузки/H850-backup/lun1/xbl.bin scripts/build.sh RELEASE
```

Результат: `out/Mu-h1-RELEASE.img` — Android boot image v0, который aboot грузит как «ядро»:
`gzip(BootShim + SILICIUM_UEFI.fd) + h1.dtb`, BootShim переносит FD на `0x92000000`.

## Дисплей

Панель LG4946 — split-DSI **command mode**. aboot оставляет конвейер MDP5 с буфером RGB888 в
`cont_splash_mem` (0x83401000) и шлёт один кадр на каждый `CTL_START`. В SEC (`IstariPkg`
PlatformSecLib) прошивка:

1. находит SSPP, которые читают из `cont_splash_mem`, и переводит их в XRGB8888
   (format `0x000236FF`, unpack `0x03020001`, stride × 4/3, адрес правой половины пересчитывается);
2. сбрасывает CTL и запускает кадр;
3. включает **autorefresh** пинг-понгов с tear check — панель обновляется сама, в том числе после
   `ExitBootServices` (иначе у Windows был бы застывший экран).

DSI, PLL и саму панель код не трогает. Отключается PCD `PcdMdpConvertTo32bpp` / `PcdMdpAutoRefresh`.

## Карта памяти

Из `uefiplat.cfg` (SoC) и резервов LG из стокового DTS (modem, peripheral, splash, splash_hdmi,
ramoops, crash_fb). ОЗУ описано статически как 4 ГБ (`0x80000000–0x17FFFFFFF`) — RAM-разделы из
SMEM не запрашиваются.

## Что не проверено

Ничего из этого ещё не запускалось на телефоне. Не проверены: принимает ли aboot с эксплойтом
неподписанный образ, работает ли autorefresh на LG4946, проходят ли SmemDxe/ClockDxe/UFSDxe
(у G0245D SmemDxe зависал), верна ли статическая карта для верхних 2 ГБ.

## ⚠ Прошивка

Критичные разделы не трогать (см. README Alpine-порта). Если LG fastboot поддерживает
`fastboot boot` — пробовать только так, образ грузится в ОЗУ.
