cmake_minimum_required(VERSION 3.16)

# Единственное место версии: попадает в version.h, ресурс Windows (app.rc), имена артефактов (scripts/*).
project(StrikeLite VERSION 0.9.2 LANGUAGES C CXX)
set(STRIKE_COMPANY   "Strike Lite Team")                 # TODO: ваше имя/ник — видно в свойствах exe
set(STRIKE_COPYRIGHT "Copyright (C) 2026 Strike Lite Team")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Без этой политики LTO молча игнорируется для зависимостей (raylib, glm) — они собираются без него.
cmake_policy(SET CMP0069 NEW)
set(CMAKE_POLICY_DEFAULT_CMP0069 NEW)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(STRIKE_LTO            "Link-time optimization в Release"                      ON)
option(STRIKE_NATIVE         "-march=native (НЕ переносимо на другие процессоры!)"   OFF)
option(STRIKE_STATIC_RUNTIME "Статическая линковка рантайма (без libstdc++/VC++ Redist)" ON)
option(STRIKE_STRIP          "Убрать отладочные символы из exe в Release (MinGW): меньше размер" ON)
option(BUILD_MOVEMENT_TEST   "Собрать автономный тест движения"                     ON)

if(WIN32)
  enable_language(RC)
endif()

# ---- Рантайм и оптимизации (до FetchContent: касаются и raylib) ----
if(MSVC)
  if(STRIKE_STATIC_RUNTIME)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")   # /MT — без VC++ Redist
  endif()
else()
  # -O2: предсказуемо; -O3 здесь не даёт заметного выигрыша.
  # -ffunction-sections/-fdata-sections + --gc-sections (ниже) выкидывают из exe неиспользуемый код raylib/GLM.
  set(CMAKE_C_FLAGS_RELEASE   "-O2 -DNDEBUG -ffunction-sections -fdata-sections")
  set(CMAKE_CXX_FLAGS_RELEASE "-O2 -DNDEBUG -ffunction-sections -fdata-sections")
endif()
if(STRIKE_LTO)
  include(CheckIPOSupported)
  check_ipo_supported(RESULT IPO_OK OUTPUT IPO_MSG LANGUAGES C CXX)
  if(IPO_OK)
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
  else()
    message(STATUS "LTO недоступно: ${IPO_MSG}")
  endif()
endif()

# ---- Зависимости (FetchContent): raylib (окно/ввод/GL/звук) + GLM ----
include(FetchContent)
set(BUILD_EXAMPLES    OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)           # статическая линковка -> один exe
set(GLM_BUILD_TESTS   OFF CACHE BOOL "" FORCE)

FetchContent_Declare(raylib
  GIT_REPOSITORY https://github.com/raysan5/raylib.git
  GIT_TAG 5.0
  GIT_SHALLOW TRUE)
FetchContent_Declare(glm
  GIT_REPOSITORY https://github.com/g-truc/glm.git
  GIT_TAG 1.0.1
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(raylib glm)

# ---- Версия: version.h и ресурс Windows ----
set(STRIKE_GIT_HASH "nogit")
find_package(Git QUIET)
if(GIT_FOUND)
  execute_process(COMMAND ${GIT_EXECUTABLE} rev-parse --short HEAD
                  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                  OUTPUT_VARIABLE GIT_OUT OUTPUT_STRIP_TRAILING_WHITESPACE
                  ERROR_QUIET RESULT_VARIABLE GIT_RES)
  if(GIT_RES EQUAL 0 AND GIT_OUT)
    set(STRIKE_GIT_HASH ${GIT_OUT})
  endif()
endif()
if(CMAKE_BUILD_TYPE)
  set(STRIKE_BUILD_TYPE ${CMAKE_BUILD_TYPE})
else()
  set(STRIKE_BUILD_TYPE "multi-config")
endif()
set(GENERATED_DIR ${CMAKE_BINARY_DIR}/generated)
configure_file(cmake/version.h.in ${GENERATED_DIR}/version.h @ONLY)

# ---- Игра ----
file(GLOB_RECURSE GAME_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/*.cpp)
list(FILTER GAME_SOURCES EXCLUDE REGEX "platform_(win|linux)\\.cpp$")      # платформенный файл выбираем сами
if(WIN32)
  set(STRIKE_ICON_PATH     ${CMAKE_SOURCE_DIR}/resources/icon.ico)
  set(STRIKE_MANIFEST_PATH ${CMAKE_SOURCE_DIR}/resources/app.manifest)
  configure_file(cmake/app.rc.in ${GENERATED_DIR}/app.rc @ONLY)
  list(APPEND GAME_SOURCES ${CMAKE_SOURCE_DIR}/src/Platform/platform_win.cpp ${GENERATED_DIR}/app.rc)
else()
  list(APPEND GAME_SOURCES ${CMAKE_SOURCE_DIR}/src/Platform/platform_linux.cpp)
endif()

add_executable(game ${GAME_SOURCES})
target_include_directories(game PRIVATE ${CMAKE_SOURCE_DIR}/src ${GENERATED_DIR})
target_link_libraries(game PRIVATE raylib glm::glm)

if(MSVC)
  # /fp:precise — без агрессивных float-оптимизаций (детерминизм симуляции движения)
  target_compile_options(game PRIVATE /W3 /utf-8 /fp:precise)
  target_link_options(game PRIVATE /MANIFEST:NO)         # манифест подключаем сами из app.rc
else()
  # -ffp-contract=off: компилятор не склеивает a*b+c в FMA => одинаковые float-результаты на Linux и Windows.
  # Никакого -ffast-math: он ломает детерминизм и порядок операций.
  target_compile_options(game PRIVATE -Wall -Wextra -Wno-unused-parameter -ffp-contract=off)
  if(STRIKE_NATIVE)
    target_compile_options(game PRIVATE -march=native)
  endif()
endif()

if(NOT MSVC AND CMAKE_BUILD_TYPE STREQUAL "Release")
  target_link_options(game PRIVATE -Wl,--gc-sections)
  if(MINGW AND STRIKE_STRIP)
    target_link_options(game PRIVATE -s)
  endif()
endif()

if(WIN32)
  target_link_libraries(game PRIVATE shell32 dbghelp psapi ws2_32)
  if(NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
    set_target_properties(game PROPERTIES WIN32_EXECUTABLE TRUE)       # без чёрного окна консоли
    if(MSVC)
      target_link_options(game PRIVATE /ENTRY:mainCRTStartup)          # остаёмся на обычном main()
    endif()
  endif()
endif()
if(STRIKE_STATIC_RUNTIME AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  if(MINGW)
    target_link_options(game PRIVATE -static -static-libgcc -static-libstdc++)
  elseif(UNIX AND NOT APPLE)
    # -rdynamic: в crash.txt будут имена функций, а не только адреса
    target_link_options(game PRIVATE -static-libgcc -static-libstdc++ -rdynamic)
  endif()
endif()

# Иконка и ассеты рядом с исполняемым файлом
add_custom_command(TARGET game POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_SOURCE_DIR}/resources/icon.png $<TARGET_FILE_DIR:game>/icon.png)
add_custom_command(TARGET game POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:game>/assets)

# Автономный тест модуля движения (без raylib/glm): ./movement_test
if(BUILD_MOVEMENT_TEST)
  add_executable(movement_test tests/movement_test.cpp
    src/Movement/MovementSystem.cpp src/Movement/MovementConfig.cpp src/Movement/WeaponSpeeds.cpp)
  target_include_directories(movement_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
  if(NOT MSVC)
    target_compile_options(movement_test PRIVATE -ffp-contract=off)
  endif()
endif()
# ---- Установка (Linux: бинарник, ассеты, .desktop, иконка) ----
if(UNIX AND NOT APPLE)
  include(GNUInstallDirs)
  set(STRIKE_INSTALL_DIR "${CMAKE_INSTALL_DATADIR}/strike-lite")
  install(TARGETS game RUNTIME DESTINATION "${STRIKE_INSTALL_DIR}")
  install(DIRECTORY "${CMAKE_SOURCE_DIR}/assets" DESTINATION "${STRIKE_INSTALL_DIR}")
  install(FILES "${CMAKE_SOURCE_DIR}/resources/icon.png" DESTINATION "${STRIKE_INSTALL_DIR}")
  install(FILES "${CMAKE_SOURCE_DIR}/packaging/linux/strike-lite.desktop"
          DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
  install(FILES "${CMAKE_SOURCE_DIR}/resources/icon.png"
          DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps"
          RENAME strike-lite.png)
  install(FILES "${CMAKE_SOURCE_DIR}/resources/icon.png"
          DESTINATION "${CMAKE_INSTALL_DATADIR}/pixmaps"
          RENAME strike-lite.png)
  install(CODE "
    set(_prefix \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}\")
    file(MAKE_DIRECTORY \"\${_prefix}/${CMAKE_INSTALL_BINDIR}\")
    execute_process(COMMAND \"\${CMAKE_COMMAND}\" -E create_symlink
      \"../${STRIKE_INSTALL_DIR}/game\"
      \"\${_prefix}/${CMAKE_INSTALL_BINDIR}/strike-lite\")
    if(\"\$ENV{DESTDIR}\" STREQUAL \"\")
      execute_process(COMMAND update-desktop-database -q \"\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_DATADIR}/applications\" ERROR_QUIET)
      execute_process(COMMAND gtk-update-icon-cache -q -t -f \"\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_DATADIR}/icons/hicolor\" ERROR_QUIET)
    endif()
  ")
endif()
