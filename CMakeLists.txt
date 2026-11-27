# Lumora – All-in-One-Emulator für die PSP
# Bauen:  psp-cmake -B build -S . && cmake --build build -j
cmake_minimum_required(VERSION 3.16)
project(lumora C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_EXTENSIONS ON)
add_compile_options(-O2 -G0 -Wall -Wextra -Wno-unused-parameter)

if(NOT PSP)
  message(FATAL_ERROR "Bitte mit psp-cmake konfigurieren (PSP-Toolchain).")
endif()

# ---------------------------------------------------------------- Hülle (MIT)
add_library(lumora_shell STATIC
  src/core/core.c
  src/platform/gfx.c
  src/platform/audio.c
  src/platform/input.c
  src/platform/fs.c
  src/ui/theme.c
  src/ui/screens.c
)
target_include_directories(lumora_shell PUBLIC src)

set(LUMORA_PSP_LIBS
  intraFont pspgu pspgum pspdisplay pspge pspctrl pspaudio psppower psprtc pspvfpu
  stdc++ m pspdebug pspnet pspnet_inet)

# ---------------------------------------------------------------- Kerne
# Teile von libretro-common, die Kerne bei statischem Linken vom Frontend erwarten.
set(LIBRETRO_COMMON_FILES
  compat/compat_posix_string.c compat/compat_snprintf.c compat/compat_strcasestr.c
  compat/compat_strl.c compat/fopen_utf8.c encodings/encoding_utf.c
  file/file_path.c file/file_path_io.c streams/file_stream.c
  streams/file_stream_transforms.c string/stdstring.c time/rtime.c
  vfs/vfs_implementation.c)

# lumora_core(<name> <system-id> <anzeigename> <kern-verzeichnis>
#             [COMMON <libretro-common-pfad im kern>] [MAKE_ARGS …])
function(lumora_core NAME SYS_ID SYS_NAME CORE_DIR)
  cmake_parse_arguments(LC "" "COMMON" "MAKE_ARGS" ${ARGN})
  set(core_src ${CMAKE_SOURCE_DIR}/third_party/cores/${CORE_DIR})
  set(core_lib ${core_src}/${NAME}_libretro_psp1.a)

  add_custom_command(
    OUTPUT ${core_lib}
    COMMAND ${CMAKE_COMMAND} -E env PSPDEV=$ENV{PSPDEV} PATH=$ENV{PSPDEV}/bin:$ENV{PATH}
            make ${LC_MAKE_ARGS} platform=psp1 -j8
    WORKING_DIRECTORY ${core_src}
    COMMENT "Baue libretro-Kern ${NAME} für die PSP"
    VERBATIM)
  add_custom_target(core_${NAME} DEPENDS ${core_lib})

  set(target lumora_${NAME})
  add_executable(${target} src/main.c)
  add_dependencies(${target} core_${NAME})
  set_target_properties(${target} PROPERTIES LINKER_LANGUAGE CXX)
  target_compile_definitions(${target} PRIVATE
    LUMORA_SYSTEM_ID="${SYS_ID}"
    LUMORA_SYSTEM_NAME="${SYS_NAME}"
    LUMORA_MODULE_NAME="Lumora ${SYS_ID}")
  set(extra_libs "")
  if(LC_COMMON)
    set(common_dir ${core_src}/${LC_COMMON})
    list(TRANSFORM LIBRETRO_COMMON_FILES PREPEND ${common_dir}/ OUTPUT_VARIABLE common_src)
    add_library(retro_common_${NAME} STATIC ${common_src})
    target_include_directories(retro_common_${NAME} PRIVATE ${common_dir}/include)
    target_compile_options(retro_common_${NAME} PRIVATE -w)
    target_compile_definitions(retro_common_${NAME} PRIVATE __LIBRETRO__ HAVE_STRINGS_H)
    set(extra_libs retro_common_${NAME})
  endif()
  target_link_libraries(${target} PRIVATE lumora_shell ${core_lib} ${extra_libs} ${LUMORA_PSP_LIBS})

  set(icon ${CMAKE_SOURCE_DIR}/assets/eboot/${SYS_ID}/ICON0.PNG)
  set(pic  ${CMAKE_SOURCE_DIR}/assets/eboot/${SYS_ID}/PIC1.PNG)
  create_pbp_file(
    TARGET ${target}
    TITLE "Lumora · ${SYS_NAME}"
    ICON_PATH ${icon}
    BACKGROUND_PATH ${pic}
    OUTPUT_DIR ${CMAKE_BINARY_DIR}/LUMORA_${SYS_ID}
    VERSION 00.10)
endfunction()

lumora_core(gpsp     GBA "Game Boy Advance" gpsp)
lumora_core(gambatte GB  "Game Boy / Color" gambatte
  COMMON libgambatte/libretro-common MAKE_ARGS -f Makefile.libretro)
