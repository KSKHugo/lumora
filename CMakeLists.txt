# Lumora – All-in-One-Emulator für die PSP
# Bauen:  psp-cmake -B build -S . && cmake --build build -j
cmake_minimum_required(VERSION 3.16)
project(lumora VERSION 0.1.0 LANGUAGES C CXX)

# PSP-Versionsformat für PARAM.SFO (APP_VER): 0.1.0 → 00.10
set(LUMORA_APP_VER "00.10")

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
  src/platform/sfx.c
  src/platform/input.c
  src/platform/fs.c
  src/ui/theme.c
  src/ui/screens.c
  src/ui/lang.c
  src/platform/mman_psp.c
  src/platform/exec.c
)
target_include_directories(lumora_shell PUBLIC src)
# Jeder sceGuStart – auch aus Kernen wie Snes9x oder FCEUmm – geht über __wrap_sceGuStart in gfx.c:
# Er wartet, bis Lumoras parallel laufendes Zeichnen fertig ist (siehe lm_gfx_set_game_mode).
target_link_options(lumora_shell INTERFACE "-Wl,--wrap=sceGuStart")
target_compile_definitions(lumora_shell PUBLIC LUMORA_VERSION="${PROJECT_VERSION}")

set(LUMORA_PSP_LIBS
  pspgu pspgum pspdisplay pspge pspctrl pspaudio psppower psprtc pspvfpu psputility
  stdc++ z m pspdebug pspnet pspnet_inet pspsystemctrl_user)

# Fertiges Paket: build/dist/PSP/GAME/LUMORA/{EBOOT.PBP, CORES/<SYSTEM>/EBOOT.PBP}
set(LUMORA_DIST ${CMAKE_BINARY_DIR}/dist/PSP/GAME/LUMORA)

# ---------------------------------------------------------------- Startbildschirm
add_executable(lumora_launcher
  src/launcher/launcher.c
  src/launcher/pspcontent.c
  src/launcher/image.c
  src/launcher/launch.c
  src/launcher/autostart.c)
set_target_properties(lumora_launcher PROPERTIES LINKER_LANGUAGE C)
target_link_libraries(lumora_launcher PRIVATE lumora_shell png ${LUMORA_PSP_LIBS})
create_pbp_file(
  TARGET lumora_launcher
  TITLE "Lumora"
  ICON_PATH ${CMAKE_SOURCE_DIR}/assets/eboot/LUMORA/ICON0.PNG
  BACKGROUND_PATH ${CMAKE_SOURCE_DIR}/assets/eboot/LUMORA/PIC1.PNG
  OUTPUT_DIR ${LUMORA_DIST}
  VERSION ${LUMORA_APP_VER})

# ---------------------------------------------------------------- XMB-Plugin für den Autostart
include(${PSPDEV}/psp/share/AddPrxModule.cmake)
add_prx_module(lumora_boot src/boot/boot.c ${CMAKE_SOURCE_DIR}/src/boot/exports.exp)
target_link_libraries(lumora_boot PRIVATE pspsystemctrl_user pspctrl)
add_custom_command(TARGET lumora_boot POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory ${LUMORA_DIST}
  COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:lumora_boot>.prx ${LUMORA_DIST}/LUMOBOOT.PRX
  COMMENT "Kopiere LUMOBOOT.PRX ins Paket")
add_dependencies(lumora_launcher lumora_boot)

# ---------------------------------------------------------------- Kerne
# Teile von libretro-common, die Kerne bei statischem Linken vom Frontend erwarten.
set(LIBRETRO_COMMON_FILES
  compat/compat_posix_string.c compat/compat_snprintf.c compat/compat_strcasestr.c
  compat/compat_strl.c compat/fopen_utf8.c encodings/encoding_utf.c
  file/file_path.c file/file_path_io.c streams/file_stream.c
  streams/file_stream_transforms.c string/stdstring.c time/rtime.c
  vfs/vfs_implementation.c encodings/encoding_crc32.c
  formats/png/rpng.c streams/trans_stream.c streams/trans_stream_zlib.c streams/trans_stream_pipe.c)

# lumora_core(<name> <system-id> <anzeigename> <kern-verzeichnis>
#             [DIRS <ROM-Ordner, kommagetrennt>] [COMMON <libretro-common-pfad im kern>]
#             [NOSPACE_MAKEFILE <makefile>] [PSP_CFLAGS <flags>] [MAKE_APPEND <zeile>] [MAKE_ARGS …])
#             [EXTRA_SRC <dateien>] [WRAP <funktionen, per -Wl,--wrap umgeleitet>]
# Eigene Änderungen am Kern liegen als third_party/patches/<kern-verzeichnis>/*.patch und werden
# vor dem Bauen angewendet (tools/apply_patches.sh); die Submodule bleiben auf dem libretro-Stand.
# NOSPACE_MAKEFILE: erzeugt Makefile.lumora ohne realpath-Include (Projektpfad enthält Leerzeichen).
# PSP_CFLAGS: an die Zeile „CFLAGS += -DPSP …“ angehängt; MAKE_APPEND: Zeile am Ende von Makefile.lumora.
function(lumora_core NAME SYS_ID SYS_NAME CORE_DIR)
  cmake_parse_arguments(LC "" "COMMON;DIRS;NOSPACE_MAKEFILE;PSP_CFLAGS;MAKE_APPEND" "MAKE_ARGS;EXTRA_SRC;WRAP" ${ARGN})
  if(NOT LC_DIRS)
    set(LC_DIRS ${SYS_ID})
  endif()
  set(pre_cmd "")
  if(LC_NOSPACE_MAKEFILE)
    set(pre_cmd COMMAND sh ${CMAKE_SOURCE_DIR}/tools/nospace_makefile.sh ${LC_NOSPACE_MAKEFILE} Makefile.lumora "--cflags=${LC_PSP_CFLAGS}" "--append=${LC_MAKE_APPEND}")
    list(APPEND LC_MAKE_ARGS -f Makefile.lumora)
  endif()
  set(core_src ${CMAKE_SOURCE_DIR}/third_party/cores/${CORE_DIR})
  set(core_lib ${core_src}/${NAME}_libretro_psp1.a)
  # Lumora-eigene Änderungen am Kern (third_party/patches/<kern>/*.patch), vor dem Bauen angewendet
  set(patch_dir ${CMAKE_SOURCE_DIR}/third_party/patches/${CORE_DIR})
  file(GLOB core_patches ${patch_dir}/*.patch)

  add_custom_command(
    OUTPUT ${core_lib}
    COMMAND sh ${CMAKE_SOURCE_DIR}/tools/apply_patches.sh ${core_src} ${patch_dir}
    ${pre_cmd}
    COMMAND ${CMAKE_COMMAND} -E env PSPDEV=$ENV{PSPDEV} PATH=$ENV{PSPDEV}/bin:$ENV{PATH}
            make ${LC_MAKE_ARGS} platform=psp1 -j8
    WORKING_DIRECTORY ${core_src}
    DEPENDS ${core_patches}
    COMMENT "Baue libretro-Kern ${NAME} für die PSP"
    VERBATIM)
  add_custom_target(core_${NAME} DEPENDS ${core_lib})

  set(target lumora_${NAME})
  add_executable(${target} src/main.c ${LC_EXTRA_SRC})
  foreach(sym ${LC_WRAP})
    target_link_options(${target} PRIVATE "-Wl,--wrap=${sym}")
  endforeach()
  add_dependencies(${target} core_${NAME})
  set_target_properties(${target} PROPERTIES LINKER_LANGUAGE CXX)
  target_compile_definitions(${target} PRIVATE
    LUMORA_SYSTEM_ID="${SYS_ID}"
    LUMORA_SYSTEM_NAME="${SYS_NAME}"
    LUMORA_ROM_DIRS="${LC_DIRS}"
    LUMORA_MODULE_NAME="Lumora ${SYS_ID}")
  set(extra_libs "")
  if(LC_COMMON)
    set(common_dir ${core_src}/${LC_COMMON})
    set(common_src "")
    foreach(f ${LIBRETRO_COMMON_FILES})
      if(EXISTS ${common_dir}/${f})
        list(APPEND common_src ${common_dir}/${f})
      endif()
    endforeach()
    add_library(retro_common_${NAME} STATIC ${common_src})
    target_include_directories(retro_common_${NAME} PRIVATE ${common_dir}/include)
    target_compile_options(retro_common_${NAME} PRIVATE -w)
    target_compile_definitions(retro_common_${NAME} PRIVATE __LIBRETRO__ HAVE_STRINGS_H HAVE_ZLIB)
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
    OUTPUT_DIR ${LUMORA_DIST}/CORES/${SYS_ID}
    VERSION ${LUMORA_APP_VER})
endfunction()

# gpsp, Gambatte und RACE: Farben gleich im PSP-Format BGR 5551 ausgeben (eigene Schalter der Kerne,
# eigentlich für die PS2), Lumora spart sich den Rot-Blau-Tausch (siehe s_native_psm in core.c).
lumora_core(gpsp     GBA "Game Boy Advance" gpsp
  NOSPACE_MAKEFILE Makefile MAKE_APPEND "CFLAGS += -DUSE_XBGR1555_FORMAT")
lumora_core(gambatte GB  "Game Boy / Color" gambatte
  COMMON libgambatte/libretro-common
  MAKE_ARGS -f Makefile.libretro VIDEO_RGB565=0 "PLATFORM_DEFINES=-DPSP -DVIDEO_ABGR1555")
lumora_core(fceumm NES "NES / Famicom" fceumm
  COMMON src/drivers/libretro/libretro-common MAKE_ARGS -f Makefile.libretro)
lumora_core(snes9x2005 SNES "Super Nintendo" snes9x2005 COMMON libretro-common)
# USE_BGR565: PicoDrive zeichnet direkt im Farbformat der PSP-GPU (wie die native PSP-Fassung);
# Lumora spart sich dann den Rot-Blau-Tausch für jedes Pixel (siehe s_core_bgr565 in core.c).
lumora_core(picodrive SEGA "Sega MD · SMS · GG" picodrive
  DIRS "MD,SMS,GG" NOSPACE_MAKEFILE Makefile.libretro COMMON platform/libretro/libretro-common
  PSP_CFLAGS -DUSE_BGR565)
# EXTRA_SRC/WRAP: Messversion – zerlegt die Rechenzeit von RACE im Protokoll (siehe prof_race.c)
lumora_core(race NGP "Neo Geo Pocket" race COMMON libretro-common
  NOSPACE_MAKEFILE Makefile MAKE_APPEND "CFLAGS += -DABGR1555"
  EXTRA_SRC src/core/prof_race.c
  WRAP myGraphicsBlitLine ngpSoundExecute sound_update dac_update)
lumora_core(mednafen_pce_fast PCE "PC Engine" beetle-pce-fast COMMON libretro-common)
lumora_core(mednafen_wswan WS "WonderSwan" beetle-wswan COMMON libretro-common)
lumora_core(handy LYNX "Atari Lynx" handy COMMON libretro-common)
