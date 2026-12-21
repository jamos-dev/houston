# Практические заметки

[English](../notes.md) · **Русский**

Все команды выполняются из корня Houston. Описание подсистем и дерево файлов приведены в [архитектуре](architecture.md).

## Выбор ядра для отладки

| Сборка | ELF для GDB | Пример объекта |
|---|---|---|
| `make iso` | `build/houston.elf` | `build/obj/arch/i386/interrupts/idt.o` |
| `make iso VMM_TESTS=1` | `build/vmm-tests/houston.elf` | `build/vmm-tests/obj/kernel/tests/vmm_test.o` |

Обе команды заново формируют `build/houston.iso`. Загружай в GDB символы именно того ELF, который вошёл в образ. Для проверки после изменения заголовков или флагов используй `make -B iso` с нужным значением `VMM_TESTS`. Makefile не отслеживает зависимости от заголовков автоматически.

## GDB

В первом терминале выполни `make debug` или `make debug VMM_TESTS=1`. QEMU ждёт подключения на порту 1234 до начала исполнения. Во втором терминале открой соответствующий ELF. Пример для обычной сборки с GDB, поддерживающим i386, приведён ниже.

```text
gdb build/houston.elf
(gdb) target remote localhost:1234
(gdb) hbreak kernel_main
(gdb) continue
(gdb) info registers
```

Для просмотра исходных строк нужны отладочные данные. Текущие флаги Makefile не включают `-g`.

## Снимок экрана QEMU

Запусти образ через GRUB с отдельным сокетом монитора. Оставь этот терминал открытым.

```bash
make iso
qemu-system-i386 -cdrom build/houston.iso -serial stdio -smp 1 -m 64 \
  -monitor unix:build/qemu.sock,server=on,wait=off
```

Когда появится нужный экран, во втором терминале выполни команду ниже.

```bash
python3 scripts/qemu_screenshot.py build/qemu.sock build/qemu.ppm
```

[Скрипт](../../scripts/qemu_screenshot.py) отправляет команду `screendump`. Сообщение скрипта подтверждает отправку команды. Проверь наличие файла отдельно. Закрой окно этого экземпляра QEMU перед очисткой сборки. Сохраняй нужные снимки за пределами `build/` перед `make clean`.

Для прямой загрузки обычного ELF доступен вариант `qemu-system-i386 -kernel build/houston.elf -serial stdio -smp 1 -m 64`. Этот способ обходит GRUB и не проверяет содержимое ISO.
