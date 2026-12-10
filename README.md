<h1 align="center">GROOVE</h1>
<p align="center"><strong>Медиапульт для ПК на LILYGO T-Embed CC1101</strong></p>
<p align="center">
  <a href="https://github.com/kitrochii/groove-t-embed/releases/latest"><img alt="GitHub release" src="https://img.shields.io/github/v/release/kitrochii/groove-t-embed?style=flat-square&amp;color=daf972"></a>
  <img alt="ESP32-S3" src="https://img.shields.io/badge/ESP32--S3-T--Embed%20CC1101-2e3735?style=flat-square">
  <img alt="USB HID and Bluetooth LE" src="https://img.shields.io/badge/HID-USB%20%2F%20Bluetooth%20LE-2e3735?style=flat-square">
</p>
<p align="center">
  <a href="https://github.com/kitrochii/groove-t-embed/releases/latest/download/Groove-T-Embed-CC1101.bin"><strong>Скачать прошивку (.bin)</strong></a> ·
  <a href="#установка-через-launcher">Установка</a> ·
  <a href="#сборка-из-исходников">Сборка</a>
</p>

Поворачивайте энкодер, чтобы листать треки, и нажимайте его, чтобы поставить музыку на паузу. На экране — виниловая пластинка, активное подключение, заряд батареи и подсветка последней команды. Groove работает как стандартный HID-пульт: отдельная программа на ПК не нужна.

## Экраны

| USB · следующий трек | Bluetooth · воспроизведение / пауза |
| :---: | :---: |
| <img src="docs/screenshots/usb.png" width="320" alt="Главный экран Groove: USB, выделена команда Next track"> | <img src="docs/screenshots/bluetooth.png" width="320" alt="Главный экран Groove: Bluetooth, выделена команда Play / Pause, янтарный акцент"> |
| **Настройки · выбор акцента** | **Глубокий сон · подсказка перед выключением** |
| <img src="docs/screenshots/settings.png" width="320" alt="Экран настроек Groove, выбран сиреневый акцент"> | <img src="docs/screenshots/sleep.png" width="320" alt="Главный экран с полной полосой удержания и подсказкой Release to sleep"> |

Рендеры экранов получены из кода интерфейса прошивки. [Макет интерфейса](preview.svg).

## Установка через Launcher

1. Скачайте [`Groove-T-Embed-CC1101.bin`](https://github.com/kitrochii/groove-t-embed/releases/latest/download/Groove-T-Embed-CC1101.bin) и скопируйте его на microSD.
2. Откройте **Launcher → SD**, выберите файл, затем **Install**. Образ приложения устанавливается в слот Launcher.
3. Подключите USB-C **кабелем с передачей данных** либо добавьте **Groove Media Dial** в настройках Bluetooth ПК. В режиме **Auto** USB имеет приоритет, а при его отсутствии команды идут по Bluetooth LE.

Поддерживаемая плата: **LILYGO T-Embed CC1101**, ESP32-S3, ST7789 320 × 170. У обычной T-Embed без CC1101 другая разводка.

## Управление

| Действие | На главном экране |
|---|---|
| Поворот вправо / влево | Следующий / предыдущий трек |
| Нажатие энкодера | Воспроизведение / пауза |
| Короткое нажатие рычажка «Назад» | Открыть настройки |
| Удержание «Назад» 1,5 с и отпускание | Глубокий сон |

В настройках поверните энкодер, чтобы выбрать строку, и нажмите его, чтобы изменить значение. Повторное нажатие сохраняет настройку. Рычажок «Назад» отменяет редактирование или закрывает меню. Доступны режим подключения, яркость, акцент **Lime / Lilac / Amber** и инверсия направления энкодера. В режиме **Bluetooth** кабель можно оставить подключённым для питания.

Чтобы разбудить плату, нажмите рычажок «Назад» ещё раз. Если в Launcher разрешён запуск после Deep Sleep, нажмите энкодер на его стартовом экране, чтобы открыть меню. При установке без Launcher после пробуждения снова запустится Groove.

Экран подтверждает отправку команды. Название трека и состояние воспроизведения недоступны через стандартные HID-медиаклавиши.

## Сборка из исходников

Из корня репозитория с установленным [PlatformIO](https://platformio.org/install/cli):

```sh
pio run
```

Образ приложения: `.pio/build/t-embed-cc1101/firmware.bin`. Его можно установить через Launcher.

<details>
<summary>Установка без Launcher</summary>

Переведите плату в режим загрузчика ESP32-S3: удерживайте кнопку энкодера при подключении USB или сбросе, затем отпустите её после появления порта. Запустите `pio run -t upload`. Прямая загрузка записывает таблицу разделов и заменяет установленный Launcher.

</details>
