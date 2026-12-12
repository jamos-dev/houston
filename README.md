# Houston — учебное ядро ОС i386

## Описание

Учебное ядро операционной системы для архитектуры i386 (32-bit x86).
Проект для изучения разработки ОС: загрузка, память, прерывания, драйверы,
многозадачность и системные механизмы.

## Архитектура

- **ISA:** i386 / 32-bit x86
- **Режим:** Protected Mode
- **Язык:** GNU C99 + NASM
- **Загрузчик:** GRUB 2 (Multiboot 1)
- **Формат ядра:** ELF32
- **Эмулятор:** QEMU System i386

## Структура проекта

```
houston/
├── include/
│   ├── arch/i386/    # Заголовки архитектуры (GDT, IDT, PIC, PIT, IO, CPU)
│   ├── kernel/       # Заголовки ядра (boot, memory, console)
│   ├── drivers/      # Заголовки драйверов (VGA)
│   └── lib/          # Заголовки библиотек (string)
├── src/
│   ├── arch/i386/    # Архитектурно-зависимый код (ASM + C)
│   │   ├── boot/     # Entry point
│   │   ├── cpu/      # CPU control
│   │   ├── gdt/      # GDT
│   │   ├── interrupts/# IDT, PIC stubs
│   │   ├── io/       # I/O port access
│   │   └── timer/    # PIT
│   ├── kernel/       # Ядро (main, boot, memory, console)
│   ├── drivers/      # Драйверы (VGA)
│   └── lib/          # Библиотеки (string)
├── boot/             # GRUB конфигурация
├── linker/           # Linker script
├── scripts/          # Вспомогательные скрипты
├── docs/             # Документация
├── Makefile          # Сборка
└── build/            # Результаты сборки (generated)
```

## Сборка и запуск

```bash
make        # Собрать ядро
make iso    # Создать ISO образ
make run    # Запустить в QEMU
make clean  # Очистить
```

## Инструменты

- Cross-compiler: `i686-elf-gcc`
- NASM для ASM-файлов
- QEMU для эмуляции
- GDB для отладки

## Roadmap

Полный план разработки в `docs/roadmap.md`.

## Лицензия

Проект создан в учебных целях.
