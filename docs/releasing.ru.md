[English](releasing.md) · [Українська](releasing.uk.md) · [Русский](releasing.ru.md)

# Сборка и публикация

Выполните команды из корня репозитория в Linux. Потребуются Zig 0.13, компилятор C и Python 3. Перед упаковкой увеличьте номер в `src/version.h` (X.Y или X.Y.Z), обновите инструкции и ссылки.

```sh
zig cc -target x86_64-windows-gnu -O2 -s -municode -Wl,--subsystem,windows \
  src/glide.c -o Glide.exe -luser32 -lshell32 -lgdi32 -ladvapi32 -lcomdlg32 -ldwmapi -lwinhttp -lbcrypt
cc -O2 src/test.c -lm -o /tmp/glide-motion && /tmp/glide-motion
cc -O2 tests/manifest.c -o /tmp/glide-manifest && /tmp/glide-manifest
python3 tools/package.py Glide.exe
sha256sum -c SHA256SUMS
zig cc -target x86_64-windows-gnu -O2 tests/update_win.c -o updater-test.exe -lwinhttp -lbcrypt -ladvapi32
```

Поместите updater-test.exe и копии обоих файлов из `updates/` во временную папку Windows. Запустите там `updater-test.exe --replace-test-exe`. Тест использует локальные ответы и заменяет собственный файл. Проверьте результат командой `fc.exe /b updater-test.exe Glide.exe`. Проверьте в Windows все три языка, значок в трее, исключения и прокрутку.

Включите в один коммит код, документацию, новый ZIP, SHA256SUMS и оба файла обновления. Исключите учётные и личные данные, тестовые программы и резервные копии. Создайте тег и выполните `git push --atomic origin main refs/tags/vX.Y` с нужной версией. Опубликуйте ссылку на ZIP. Проверьте доступ без авторизации, контрольную сумму ZIP и соответствие файла из тега манифесту в main. Ограничьте права записи, поскольку репозиторий управляет обновлениями. Не перемещайте опубликованные теги.
