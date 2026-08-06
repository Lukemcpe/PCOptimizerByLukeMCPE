PC Setup & Optimizer (C++ / Win32)
Русский | English

Русский:
Легковесная нативная утилита с графическим интерфейсом для автоматической установки популярного ПО на чистую систему и глубокой оптимизации Windows. Написана на C++ с использованием Win32 API без тяжелых сторонних фреймворков.

 Основные возможности
 Автоматическая установка ПО (через Winget)
Браузеры и общение: Google Chrome, Discord

Разработка и ИИ: IntelliJ IDEA Community, LM Studio

Игры и лаунчеры: Steam, Prism Launcher, Minecraft Launcher, Epic Games Launcher

 Оптимизация системы
Безопасность: Автоматическое создание точки восстановления системы (Checkpoint-Computer).

Электропитание: Активация скрытого режима «Максимальная производительность» (Ultimate Performance).

Глубокая очистка: Удаление временно созданных файлов (%temp%, C:\Windows\Temp), очистка кэша предзагрузки (Prefetch) и очистка Корзины через PowerShell.

Ускорение интерфейса: Предзагрузка ключевых системных DLL (shell32.dll, ole32.dll, shlwapi.dll и др.) в ОЗУ для устранения микрофризов и работы без задержек диска (Disk I/O).

 Требования к системе
ОС: Windows 10 / 11 (x64)

Пакетный менеджер: Winget (установлен в Windows по умолчанию)

Права: Права Администратора (для изменения электропитания, работы с кэшем и реестром)

 Сборка из исходного кода
Предварительные требования
Компилятор MinGW-w64 (g++)

Наличие библиотек Win32 (входят в стандартный комплект MinGW)

Лицензия
Распространяется под лицензией MIT. Свободно для использования и модификации.



English:
A lightweight, native GUI utility designed to automate essential software deployment and optimize Windows right after a clean installation. Built purely with C++ and Win32 API without heavy external frameworks.

 Features
 Automated Software Installation (via Winget)
Browsers & Communication: Google Chrome, Discord

Development & AI: IntelliJ IDEA Community, LM Studio

Gaming & Launchers: Steam, Prism Launcher, Minecraft Launcher, Epic Games Launcher

 System Optimization
Safety First: Creates a native System Restore Point (Checkpoint-Computer).

Power Plan: Enables hidden "Ultimate Performance" power scheme (powercfg).

Deep Cleanup: Wipes temporary directories (%temp%, C:\Windows\Temp), clears Prefetch cache, and empties the Recycle Bin via PowerShell.

Latency Reduction: Preloads core system DLLs (shell32.dll, ole32.dll, shlwapi.dll, etc.) directly into RAM to bypass Disk I/O delays and remove micro-stutters.

 Prerequisites
OS: Windows 10 / 11 (x64)

Package Manager: Winget (pre-installed on modern Windows builds)

Privileges: Administrator privileges required for registry, power plan, and cache management.

 Building from Source
Requirements
MinGW-w64 compiler (g++)

Standard Win32 development headers

 License
Distributed under the MIT License. Free for personal and commercial use.
