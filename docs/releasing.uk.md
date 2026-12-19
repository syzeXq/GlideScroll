[English](releasing.md) · [Українська](releasing.uk.md) · [Русский](releasing.ru.md)

# Збірка та публікація

Виконайте команди з кореня репозиторію в Linux. Потрібні Zig 0.13, компілятор C та Python 3. Перед пакуванням збільште версію в `src/version.h` (X.Y або X.Y.Z), оновіть інструкції й посилання.

```sh
zig cc -target x86_64-windows-gnu -O2 -s -municode -Wl,--subsystem,windows \
  src/glide.c -o Glide.exe -luser32 -lshell32 -lgdi32 -ladvapi32 -lcomdlg32 -ldwmapi -lwinhttp -lbcrypt
cc -O2 src/test.c -lm -o /tmp/glide-motion && /tmp/glide-motion
cc -O2 tests/manifest.c -o /tmp/glide-manifest && /tmp/glide-manifest
python3 tools/package.py Glide.exe
sha256sum -c SHA256SUMS
zig cc -target x86_64-windows-gnu -O2 tests/update_win.c -o updater-test.exe -lwinhttp -lbcrypt -ladvapi32
```

У тимчасову папку Windows помістіть updater-test.exe і копії обох файлів з `updates/`. Запустіть там `updater-test.exe --replace-test-exe`. Тест використовує локальні відповіді та замінює власний файл. Перевірте результат командою `fc.exe /b updater-test.exe Glide.exe`. Перевірте у Windows усі три мови, піктограму в системній області, винятки й прокручування.

В одному коміті збережіть код, документацію, новий ZIP, SHA256SUMS та обидва файли оновлення. Виключіть облікові й особисті дані, тестові програми та резервні копії. Створіть тег і виконайте `git push --atomic origin main refs/tags/vX.Y` із номером версії. Опублікуйте посилання на ZIP. Перевірте доступ без авторизації, контрольну суму ZIP і відповідність файлу з тегу маніфесту в main. Обмежте права запису, адже репозиторій керує оновленнями. Не переміщуйте опубліковані теги.
