# Кросс-компиляция под Windows x64 с Linux через MinGW-w64.
# Установка:  Ubuntu/Debian: sudo apt install mingw-w64      Fedora: sudo dnf install mingw64-gcc-c++ mingw64-winpthreads-static
# Использование:  cmake -S . -B build-win -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mingw.cmake -DCMAKE_BUILD_TYPE=Release
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(TC_PREFIX x86_64-w64-mingw32)

# Предпочитаем вариант с posix-потоками (полная поддержка стандартной библиотеки), иначе обычный
find_program(MINGW_CC  NAMES ${TC_PREFIX}-gcc-posix ${TC_PREFIX}-gcc)
find_program(MINGW_CXX NAMES ${TC_PREFIX}-g++-posix ${TC_PREFIX}-g++)
find_program(MINGW_RC  NAMES ${TC_PREFIX}-windres)
if(NOT MINGW_CC OR NOT MINGW_CXX OR NOT MINGW_RC)
  message(FATAL_ERROR "MinGW-w64 не найден. Ubuntu/Debian: sudo apt install mingw-w64")
endif()
set(CMAKE_C_COMPILER   ${MINGW_CC})
set(CMAKE_CXX_COMPILER ${MINGW_CXX})
set(CMAKE_RC_COMPILER  ${MINGW_RC})

set(CMAKE_FIND_ROOT_PATH /usr/${TC_PREFIX})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
