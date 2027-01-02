# Houston

[English](README.md) · **Русский**

Houston — учебное ядро для 32-битных x86, написанное на C и NASM. GRUB 2 загружает ядро, которое работает на одном процессоре в защищённом режиме на уровне привилегий Ring 0 без libc.

## Цели проекта

Цель проекта — проследить работу ядра от первой инструкции до настройки страничной адресации. Начни с [точки входа на ассемблере](src/arch/i386/boot/entry.asm), проследи инициализацию в [kernel_main](src/kernel/core/main.c) и посмотри, как ядро проверяет себя в [тестах виртуальной памяти](src/kernel/tests/vmm_test.c).

## Возможности

- Текстовый вывод через VGA и диагностика ядра.
- Глобальная таблица дескрипторов (GDT), таблица дескрипторов прерываний (IDT) и диагностика четырёх исключений процессора.
- Инициализация контроллера прерываний PIC и таймера PIT. В QEMU проверены доставка IRQ0 от таймера и управление масками всех 16 линий PIC. Штатная сборка разрешает IRQ0 таймера и IRQ1 клавиатуры (маски `0xFC/0xFF`). В тестах памяти сохраняется `IF=0`.
- Выделение физических кадров по карте памяти Multiboot, создание и удаление отображений виртуальных страниц, явное освобождение пустых таблиц страниц.
- Потоки ядра с отдельными стеками, Round Robin, вытеснением по PIT, Idle и освобождением ресурсов завершённых потоков.
- В сборке `RING3_TESTS=1` встроенная пользовательская программа проверяет защиту памяти, ограничения привилегий и 1000 возвратов из IRQ0 через IRETD. См. [результаты приёмки этапа 15](docs/ru/architecture.md#stage15-acceptance).
- Shell работает с [RAMFS](docs/ru/architecture.md#stage16-acceptance) и файлами корневого каталога [FAT16 на IDE-диске через ATA PIO](docs/ru/architecture.md#stage17-acceptance). Команды `fat` поддерживают имена ASCII 8.3 и перезапись без изменения размера.

## Архитектура

GRUB 2 загружает ELF32 по протоколу Multiboot 1. Код входа на NASM настраивает стек и передаёт в C сигнатуру загрузчика и указатель на данные Multiboot. Ядро инициализирует таблицы процессора и устройства, читает карту памяти и включает двухуровневую страничную адресацию без PAE. Размер страницы — 4 КиБ. Первые 4 МиБ отображаются тождественно. Для доступа к таблицам страниц ядро использует рекурсивное отображение.

## Инструменты

| Задача | Инструменты |
| --- | --- |
| Сборка ядра | GNU Make, NASM, `i686-elf-gcc`, `i686-elf-ld` |
| Создание загрузочного ISO | GRUB 2 (`grub-mkrescue`, модули `i386-pc`), xorriso |
| Запуск и отладка | `qemu-system-i386`, для отладки — GDB с поддержкой i386 |
| Дополнительный [скрипт снимка экрана](scripts/qemu_screenshot.py) | Python 3 |

### macOS (Homebrew)

Установи инструменты через Homebrew, затем собери и запусти Houston из корня репозитория.

```bash
brew install make nasm i686-elf-binutils i686-elf-gcc i686-elf-grub xorriso mtools qemu gdb
gmake -B run
```

В командах этого руководства на macOS используй `gmake` вместо `make`. На Apple Silicon кросс-компилятор генерирует 32-битный код x86, а QEMU эмулирует процессор. Дождись приглашения `Houston>` в окне QEMU.

На macOS команды `gmake run` и `gmake debug` включают масштабирование QEMU (`-display cocoa,zoom-to-fit=on`). Потяни за угол окна, чтобы увеличить изображение вместе с окном. Настройку можно переключить в меню **View → Zoom To Fit**.

При создании ISO Makefile сначала ищет в `PATH` команду `grub-mkrescue`, затем `i686-elf-grub-mkrescue`. Чтобы выбрать конкретный исполняемый файл, выполни `gmake iso GRUB_MKRESCUE=/path/to/grub-mkrescue`. Для сборки только ELF загрузчик GRUB не требуется.

## Сборка

Выполняй команды из корня репозитория. [Makefile](Makefile) ищет кросс-компилятор и линковщик в `PATH`. Если они находятся, например, в `/opt/cross/bin/`, выполни `export CROSS_TOOLCHAIN=/opt/cross` в текущем терминале или используй `make iso CROSS_TOOLCHAIN=/opt/cross` для одной сборки. Чтобы вернуться к поиску в `PATH`, выполни `unset CROSS_TOOLCHAIN`.

```bash
make iso
```

Команда собирает `build/houston.elf` и упаковывает его в `build/houston.iso`. Для сборки только ELF выполни `make`.

## Запуск

```bash
qemu-system-i386 -cdrom build/houston.iso -m 64 -smp 1
```

Команда `make run` объединяет сборку ISO и запуск QEMU с 64 МиБ RAM. После успешной загрузки на экране VGA появятся строки ниже. Shell читает очередь клавиатуры и ждёт прерывания через `HLT`, когда очередь пуста. После приглашения `Houston> ` видны вводимые символы. Backspace удаляет символ. Введите `help` и нажмите Enter, чтобы увидеть доступные команды.

```text
[PAGING] Recursive mapping verified
[HEAP] Mapped 16 pages
[RAMFS] Root directory ready
[PS/2] IRQ1 ready
[ATA] No device detected

Houston> help
Available commands:
  help   - Show available commands
  clear  - Clear the screen
  ticks  - Show system tick count
  mem    - Show memory statistics
  mkdir  - Create a directory
  touch  - Create an empty file
  write  - Write text to an existing file
  cat    - Display file contents
  ls     - List directory contents
  rm     - Remove a file
  fat info - Show FAT16 volume geometry
  fat ls   - List FAT16 root files
  fat cat <name> - Display a FAT16 file (up to 4096 bytes)
  fat touch <name> - Create an empty FAT16 file
  fat create <name> <text...> - Create a FAT16 text file
  fat write <name> <text...> - Overwrite a FAT16 file of the same size
  fat rm <name> - Delete a FAT16 file
  reboot - Restart the system
  halt   - Halt the CPU
Houston> test
Unknown command: test
Houston> help abc
Usage: help
Houston>
```

Обычный запуск подключает только ISO. Сообщение `[ATA] No device detected` ожидаемо. Для загрузки с [тестовым IDE-диском](docs/ru/architecture.md#test-disk) выполни `make run-disk` (на macOS — `gmake run-disk`). Команда автоматически создаёт пустой RAW-образ `build/disk.img` размером 16 МиБ при его отсутствии. Для создания без запуска используй `make disk`. Образ сохраняется между запусками и при `make clean`. Прежние файловые команды работают с RAMFS. Для чтения геометрии FAT16 выполни [`fat info`](docs/ru/architecture.md#fat16-info). Без диска ожидается `Error: ATA disk unavailable`. На пустом диске команда вернёт `Error: Invalid boot signature`.

### Подготовленный образ FAT16

На macOS запусти `gmake run-fat16` (на Linux — `make run-fat16`). Для создания [тестового образа](docs/ru/architecture.md#fat16-image) без запуска используй `gmake disk-fat16`. Нужен Python 3. Цель `gmake debug-fat16` запускает QEMU на паузе для GDB на 127.0.0.1:1234.

При первом запуске создаётся `build/fat16.img` на 16 МиБ с HELLO.TXT, README.TXT, EMPTY.TXT и DATA.BIN. Образ сохраняется между запусками и при сборке с целью clean. Чтобы получить исходное содержимое, останови QEMU, перемести образ под другим именем и снова выполни `gmake disk-fat16`. Отдельный `build/disk.img` остаётся без изменений.

Для [проверки чтения](docs/ru/architecture.md#fat16-read-tests) на исходном образе запусти `gmake run-fat16 FAT16_TESTS=1` на macOS или `make run-fat16 FAT16_TESTS=1` на Linux. Вместо Shell ожидай четыре строки PASS и `[FAT16 TEST] SUCCESS`.

Для [проверки записи](docs/ru/architecture.md#fat16-write-tests) на исходном одноразовом образе запусти `gmake run-fat16 FAT16_WRITE_TESTS=1` на macOS или `make run-fat16 FAT16_WRITE_TESTS=1` на Linux. Ожидай `[FAT16 WRITE] SUCCESS`. Эта конфигурация запускает QEMU с `-snapshot`, поэтому изменения исчезнут при выходе.

Для [проверки ошибок FAT16](docs/ru/architecture.md#fat16-error-tests) на исходном образе запусти `gmake run-fat16 FAT16_ERROR_TESTS=1` на macOS или `make run-fat16 FAT16_ERROR_TESTS=1` на Linux. Ожидай `[FAT16 ERROR] Write attempts: 0` и `[FAT16 ERROR] SUCCESS`.

Команда [`fat ls`](docs/ru/architecture.md#fat16-ls) показывает имена и размеры обычных файлов в корне FAT16. Если файлов нет, сразу возвращается приглашение. Команда `ls` по-прежнему выводит содержимое RAMFS.

Для просмотра файла из корня выполни [`fat cat HELLO.TXT`](docs/ru/architecture.md#fat16-cat). Имя ASCII 8.3 можно вводить в любом регистре. Максимальный размер файла — 4096 байт. Непечатные байты, кроме LF, отображаются точками.

На одноразовом образе с FAT16 выполни [`fat touch TEST.TXT`](docs/ru/architecture.md#fat16-touch), затем `fat ls`. Появится пустой файл TEST.TXT. Повторный вызов для занятого имени вернёт ошибку. Команда изменяет образ. При ошибке ввода-вывода во время создания проверь образ перед перезапуском.

На одноразовом образе FAT16 с незанятым именем выполни [`fat create DEMO.TXT Hello Houston!`](docs/ru/architecture.md#fat16-create), затем `fat cat DEMO.TXT`. Текст занимает 14 байт. Между словами сохраняется один пробел. Повторный вызов не заменяет файл.

Для перезаписи этого тестового файла выполни [`fat write DEMO.TXT Hello Houston?`](docs/ru/architecture.md#fat16-write), затем `fat cat DEMO.TXT`. Размер после объединения слов должен остаться равным 14 байтам. Команда не создаёт файл и не меняет его длину.

Чтобы удалить созданный выше файл с одноразового образа, выполни [`fat rm DEMO.TXT`](docs/ru/architecture.md#fat16-rm). Команда выполняется сразу, без подтверждения. Проверь результат через `fat ls`. Кластеры освобождаются без стирания данных. Команда `rm /path` работает с RAMFS.

Команда `make debug-disk` запускает QEMU с тем же диском и приостановленным процессором. В GDB выполни `target remote 127.0.0.1:1234`, затем `continue`. Ожидаемый вывод при загрузке с диском

```text
[ATA] Primary master detected
[ATA] LBA28 supported
[ATA] Sectors: 32768
[ATA] Capacity: 16 MiB
[FAT16] Invalid boot signature
```

На пустом образе сообщение об отсутствии [сигнатуры](docs/ru/architecture.md#fat16-bpb) ожидаемо. Загрузка продолжается без форматирования.

Введите `clear`, чтобы очистить экран. Новое приглашение появится в левом верхнем углу. При вводе `clear abc` Shell выведет `Usage: clear` и сохранит текст на экране.

Введите `ticks` дважды с паузой. Значение `Ticks: N` показывает число обработанных IRQ0 и растёт примерно на 100 в секунду. При переполнении 32-битный счётчик переходит к нулю. При лишних аргументах выводится `Usage: ticks`.

Команда `mem` показывает свободные физические кадры, их объём в КиБ и статистику кучи в байтах. Поле `Bitmap capacity` описывает адресное пространство 4 ГиБ при любом объёме установленной RAM. В `Used/unavailable` входят выделенные, зарезервированные и недоступные кадры. Память кучи уже учтена в PMM.

Команда [mkdir](docs/ru/architecture.md#shell-mkdir) создаёт один каталог по абсолютному пути. Сначала создайте родителя. При успехе сразу возвращается приглашение. После перезагрузки каталоги исчезают.

```text
Houston> mkdir /home
Houston> mkdir /home/docs
Houston> mkdir /home
Error: Already exists
Houston> mkdir
Usage: mkdir <path>
```

Команда [touch](docs/ru/architecture.md#shell-touch) создаёт пустой файл по абсолютному пути. Родительский каталог должен существовать. Повторный вызов сохраняет содержимое файла и сообщает об ошибке. После примера с `mkdir` попробуйте следующие команды.

```text
Houston> touch /home/docs/hello.txt
Houston> touch /home/docs/hello.txt
Error: Already exists
Houston> touch
Usage: touch <path>
```

Команда [write](docs/ru/architecture.md#shell-write) записывает текст в существующий файл с начала, соединяя от 1 до 14 слов одиночными пробелами. После примера с `touch` выполните две записи.

```text
Houston> write /home/docs/hello.txt hello world
Houston> write /home/docs/hello.txt hi
```

В файле останется `hillo world` (11 байт). Вторая запись заменяет только первые два байта. Перевод строки и NUL не добавляются. При попытке ввести больше 127 символов Shell отклонит всю строку.

Команда [cat](docs/ru/architecture.md#shell-cat) показывает файл по абсолютному пути. Печатные ASCII-символы и переводы строк LF сохраняются, остальные байты отображаются точками. Для пустого файла сразу возвращается приглашение. Проверьте результат предыдущих записей.

```text
Houston> cat /home/docs/hello.txt
hillo world
Houston>
```

Команда [ls](docs/ru/architecture.md#shell-ls) показывает содержимое корня или каталога по абсолютному пути. После примеров выше проверьте размер файла.

```text
Houston> ls /home/docs
[FILE]  hello.txt  11 bytes
Houston> ls
[DIR]  home
```

Команда [rm](docs/ru/architecture.md#shell-rm) удаляет один файл по абсолютному пути. При успехе сразу появляется приглашение. Удалять каталоги нельзя.

```text
Houston> rm /home/docs/hello.txt
Houston> ls /home/docs
Empty directory
Houston> rm /home/docs
Error: Is a directory
```

В QEMU сначала введите `reboot x`. Shell выведет `Usage: reboot`. Команда `reboot` без аргументов сразу перезагружает виртуальную машину. После загрузки через GRUB дождитесь `Houston>` и проверьте `ticks`.

Проверяйте `halt` последней. Команда `halt x` выводит `Usage: halt`. Команда `halt` выводит `System halted.` и останавливает процессор. QEMU остаётся запущенным. Для возврата в Shell перезапустите виртуальную машину.

## Тестирование

Тест Ring 3 проверяет сложение, стек, шесть исключений #GP и пять #PF. После первых десяти исключений ядро возвращается в пользовательскую программу. После последнего оно сверяет состояние памяти, выводит `[RING3 TEST] Memory integrity: PASS` и `[RING3 TEST] Passed: 11/11` и разрешает IRQ0 при возврате в Ring 3. После первого тика ожидаются `[RING3 TEST] IRQ0 stack switch: PASS` и `[RING3 TEST] IRQ0 from Ring 3: PASS`. После 1000 тиков (около 10 секунд при 100 Гц) пользовательская программа вызывает контрольное #GP через HLT. Оно проверяется отдельно от 11 исключений. Ожидаются `[RING3 TEST] IRQ0 return to Ring 3: PASS`, `[RING3 TEST] IRQ0 memory integrity: PASS` и `[RING3 TEST] IRQ0 returns: 1000/1000`. Сообщение User RO подтверждает только подготовку страницы.

Затем программа проверяет `INT 0x80`. После `Hello from Ring 3!` ожидаются `[RING3 TEST] Syscalls: 14/14` и `[RING3 TEST] INT 0x80 return and INT 0x20 denial: PASS`.

```bash
make -B RING3_TESTS=1
qemu-system-i386 -m 64 -kernel build/ring3-tests/houston.elf
```

Запусти тесты [создания](docs/ru/architecture.md#ramfs-tests), [чтения](docs/ru/architecture.md#ramfs-read), [записи](docs/ru/architecture.md#ramfs-write-tests), [удаления файлов RAMFS](docs/ru/architecture.md#ramfs-delete-tests), [создания подкаталогов](docs/ru/architecture.md#ramfs-dir-tests) и [перечисления записей](docs/ru/architecture.md#ramfs-list-tests) через GRUB 2. Выбирай только одну тестовую конфигурацию.

```bash
make run RAMFS_TESTS=1
```

Ожидаются `[RAMFS TEST] Passed: 60/60` и `[RAMFS TEST] SUCCESS`. Ядро останавливается без запуска Shell. В тестовом дереве остаются 18 подкаталогов и 2 файла (2640 байт бюджета RAMFS). Ожидается `Frame leak: 0`.

Запусти [тесты общего файлового интерфейса](docs/ru/architecture.md#fs-tests) отдельно от `RAMFS_TESTS=1`.

```bash
make run FS_TESTS=1
```

Тестовый ELF — `build/fs-tests/houston.elf`. Ожидаются `[FS TEST] Passed: 16/16`, `Frame leak: 0` и `[FS TEST] SUCCESS`. После проверки остаются 16 каталогов (2240 байт бюджета RAMFS). Ядро останавливается без запуска Shell. При ошибке запиши номер группы и строку из сообщения `FAIL`.

Запусти интеграционные тесты менеджера виртуальной памяти (VMM) в QEMU.

```bash
make iso VMM_TESTS=1
qemu-system-i386 -cdrom build/houston.iso -m 64 -smp 1
```

После 9 тестов VMM и запуска кучи эта же сборка проверяет пользовательский стек из Ring 0. Дождитесь сообщения `[STACK TEST] SUCCESS`.

При успехе тесты завершаются этими строками. При первом сбое выводятся `FAIL` и причина ошибки.

```text
[VMM TEST] Passed: 9/9
[VMM TEST] Frame leak: 0
[VMM TEST] SUCCESS
[HEAP] Mapped 16 pages
[STACK TEST] Rollback: 5/5
[STACK TEST] SUCCESS
```

Тестовый ELF находится в `build/vmm-tests/houston.elf`. Все конфигурации используют один путь для ISO. Чтобы вернуть штатный образ, выполни `make iso`. Очистка при переключении не нужна. Команда `make clean` удаляет штатные результаты сборки и каталоги тестовых сборок. Образ `build/disk.img` и прочие файлы в `build/` сохраняются.

Запускай 13 тестов кучи отдельно. Make отклоняет одновременное включение `HEAP_TESTS=1` и `VMM_TESTS=1`.

```bash
make iso HEAP_TESTS=1
qemu-system-i386 -cdrom build/houston.iso -m 64 -smp 1
```

Тест 13 проверяет `heap_get_stats()` при выделении, фрагментации, слиянии блоков и заполнении кучи. Тесты 1 и 9 специально вызывают диагностику повторной инициализации и ошибок освобождения. Проверь последние строки VGA.

```text
[HEAP TEST] 13. Heap statistics: PASS
[HEAP TEST] Passed: 13/13
[HEAP TEST] Frame leak: 0
[HEAP TEST] SUCCESS
```

### Проверка потоков ядра

Штатная Shell работает в Boot. Для проверки вытеснения собрать отдельный ELF и запустить его в QEMU.

```bash
make -B THREAD_TESTS=1
qemu-system-i386 -m 64 -icount shift=8,sleep=off -kernel build/thread-tests/houston.elf
```

Дождаться `[thread] PASS` на экране VGA. Для отдельных запусков `exit_stress` и `lifecycle_stress` через GDB см. разделы 14.2.6.4 и 14.3.3 [архитектуры](docs/ru/architecture.md).

## Отладка

Выполни `make debug` в одном терминале. QEMU приостановит процессор до первой инструкции. Во втором терминале открой соответствующий ELF в GDB.

```bash
gdb build/houston.elf
```

```gdb
target remote localhost:1234
hbreak kernel_main
continue
info registers
```

Для тестов VMM используй `make debug VMM_TESTS=1` и `gdb build/vmm-tests/houston.elf`.
Для тестов кучи используй `make debug HEAP_TESTS=1` и `gdb build/heap-tests/houston.elf`.

## Структура проекта

| Каталог | Содержимое |
| --- | --- |
| [boot/](boot/) | Конфигурация GRUB |
| [linker/](linker/) | Сценарий компоновки ELF |
| [include/](include/) | Заголовочные файлы ядра |
| [src/arch/i386/](src/arch/i386/) | Точка входа, процессор, прерывания, страничная адресация и таймер |
| [src/kernel/](src/kernel/) | Инициализация, консоль, управление памятью и тесты |
| [src/drivers/](src/drivers/) | Драйверы устройств |
| [src/lib/](src/lib/) | Вспомогательные функции без libc |
| [scripts/](scripts/) | Утилиты для хост-системы |

## Документация

- [Архитектура и дерево исходников](docs/ru/architecture.md) · [Практические заметки и отладка](docs/ru/notes.md) · [Правила разработки](AGENTS.md) (русский)
- Спецификации прошлых этапов — [Multiboot 1](docs/ru/specs/multiboot1.md), [PMM](docs/ru/specs/pmm.md) и [Paging](docs/ru/specs/paging.md)
- История проекта — [аудит перед включением страничной адресации](docs/history/pre_paging_audit.md) и [реорганизация исходников](docs/history/source_reorganization.md) (английский)

## План разработки

Ядро создаёт и проверяет один свободный блок размером 64 КиБ. Функция `kmalloc()` выделяет память из первого подходящего блока и оставляет свободный остаток, если он занимает хотя бы 16 байт. Функция `kfree()` возвращает блок в кучу для повторного использования. При освобождении соседние свободные блоки объединяются. [Драйвер PS/2](src/drivers/input/keyboard.c) преобразует нажатия и повторы в ASCII для раскладки US с учётом Shift и Caps Lock. Основной Enter даёт LF (10), а Backspace — BS (8). Очередь вмещает 255 символов. Чтение через `keyboard_try_read()` сохраняет исходное значение IF. Штатное ядро инициализирует [буфер командной строки](src/kernel/shell/shell.c) на 128 байт. Функция `shell_run()` обновляет `last_char` и `char_count` для GDB. Shell принимает до 127 печатных символов ASCII. Backspace удаляет последний символ. Enter завершает строку, даже пустую. Shell делит строку по пробелам, обрабатывает команду и очищает строку. Лимит в 16 слов включает имя команды. При превышении лимита Shell выводит `Too many arguments`. Команды `help`, `clear`, `ticks`, `mem`, `reboot` и `halt` принимаются без аргументов. Регистр важен. Подробности — в [плане разработки](docs/ru/roadmap.md).

## Лицензия

Houston распространяется по [лицензии MIT](LICENSE) (на английском языке).

Copyright (c) 2026 Eugene Ponomarev (Jamos)
