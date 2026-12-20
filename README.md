# Houston — учебное ядро ОС i386

Houston помогает изучать загрузку ядра, работу процессора, исключения и управление памятью на примере небольшого freestanding-ядра на C и NASM. GRUB 2 загружает ELF32 по протоколу Multiboot 1. Ядро работает в 32-битном Protected Mode на одном процессоре в Ring 0.

Реализованы вывод на VGA, GDT, IDT с диагностикой четырёх исключений, разбор карты памяти, PMM, двухуровневый Paging и VMM. После инициализации ядро переходит в цикл HLT. Аппаратные IRQ отключены. Работа PIC и PIT требует отдельной проверки. Динамической кучи и многозадачности пока нет.

## Инструменты

- GNU Make, NASM, кросс-компилятор `i686-elf-gcc` и линковщик `i686-elf-ld`.
- GRUB 2 с `grub-mkrescue`, модулями i386-pc и xorriso для ISO.
- `qemu-system-i386` для запуска, GDB для отладки. Для скрипта снимка экрана нужен Python 3.

В [Makefile](Makefile) переменная `CROSS_TOOLCHAIN` указывает на локальный каталог инструментов. Если он отличается, передавай свой путь к каталогу, содержащему `bin/`, например `make iso CROSS_TOOLCHAIN=/opt/cross`.

## Сборка и запуск

Из корня репозитория выполни команды для обычной конфигурации.

```bash
make iso
qemu-system-i386 -cdrom build/houston.iso -m 64 -smp 1
```

Команда `make` собирает только `build/houston.elf`. Команда `make run` создаёт ISO и запускает QEMU с 64 МиБ RAM. Признак успешной штатной загрузки на экране — `[PAGING] Recursive mapping verified`. Затем процессор останавливается в HLT.

## Интеграционные тесты памяти

```bash
make iso VMM_TESTS=1
qemu-system-i386 -cdrom build/houston.iso -m 64 -smp 1
```

Тестовый ELF находится в `build/vmm-tests/houston.elf`. На экране ожидаются `Passed: 8/8`, `Frame leak: 0` и `[VMM TEST] SUCCESS`. При первом сбое тесты выводят `FAIL` и причину.

Обе конфигурации используют один `build/houston.iso`. Для возврата к обычному ядру снова выполни `make iso`. Очистка при переключении не нужна. Команда `make clean` удаляет весь каталог `build/`.

## Документация

- [Архитектура и дерево исходников](docs/architecture.md)
- [Этапы разработки и текущий статус](docs/roadmap.md)
- [Практические заметки и отладка](docs/notes.md)
- [Правила разработки](AGENTS.md)
- Спецификации прошлых этапов — [Multiboot 1](docs/specs/multiboot1.md), [PMM](docs/specs/pmm.md), [Paging](docs/specs/paging.md).
- История проекта — [аудит перед Paging](docs/history/pre_paging_audit.md) и [предыдущее задание на реорганизацию](docs/history/source_reorganization.md).
