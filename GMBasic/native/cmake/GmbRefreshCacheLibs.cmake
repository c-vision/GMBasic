# GmbRefreshCacheLibs.cmake — allinea la CACHE utente alle lib appena costruite.
#
# PERCHÉ. `gmb_exe_relocatable` crea `<dir>/libs/<rid>` come SYMLINK alla cache utente
# (`~/.gmbasic/libs/<rid>`), e l'rpath dell'eseguibile mette quel symlink PRIMA di
# `build/libs/<rid>`. Con `gmb_vm_host` in `bin/`, però, i percorsi `../GMBasic/build/libs`
# dal suo rpath non escono da `bin/`: la dylib viene risolta SOLO dalla cache. Se la cache
# contiene una copia vecchia, dyld carica quella e l'eseguibile muore con "Symbol not found"
# anche se in `build/libs/<rid>` c'è la versione giusta (caso reale 2026-11-30: `libgmb_3d`
# in cache del 29 nov 17:03 senza `gmb_scene_load`, aggiunto dopo — la VM/C non partiva più
# per nessuno; il C# no, perché `GmbBoot`/`LibsResolver` la cache la rinfrescano).
#
# COSA FA. Per ogni `@rpath/<lib>` da cui l'eseguibile DIPENDE (letto dall'`otool -L`):
#   - se in `build/libs/<rid>` c'è una copia PIÙ NUOVA (mtime) di quella in cache, la copia
#     sopra (atomica: `<dest>.tmp` → rename);
#   - se sono identiche, non tocca nulla (idempotente: il secondo build non riscrive).
# Criterio = quello di `gmb_boot.gmb_lib_path` (vince il mtime più recente). NON copia le
# terze parti (SDL/OpenSSL/…): quelle stanno SOLO in cache, non in `build/libs/<rid>`.
#
# Uso (POST_BUILD):
#   cmake -DEXE=<eseguibile> -DBUILD_LIBS=<build/libs/<rid>> -DCACHE_LIBS=<cache>/<rid>
#         -P GmbRefreshCacheLibs.cmake

if(NOT DEFINED EXE OR NOT DEFINED BUILD_LIBS OR NOT DEFINED CACHE_LIBS)
    message(FATAL_ERROR "GmbRefreshCacheLibs: servono -DEXE, -DBUILD_LIBS e -DCACHE_LIBS")
endif()

# La cache assente significa macchina senza terze parti scaricate: niente da allineare.
if(NOT IS_DIRECTORY "${CACHE_LIBS}")
    return()
endif()
# Senza artefatti di build non c'è nulla di più recente da proporre.
if(NOT IS_DIRECTORY "${BUILD_LIBS}")
    return()
endif()

execute_process(COMMAND otool -L "${EXE}"
                OUTPUT_VARIABLE _otool OUTPUT_STRIP_TRAILING_WHITESPACE
                ERROR_QUIET RESULT_VARIABLE _rc)
if(NOT _rc EQUAL 0)
    return()
endif()

string(REPLACE "\n" ";" _lines "${_otool}")
set(_refreshed 0)
foreach(_line IN LISTS _lines)
    if(NOT _line MATCHES "^[ \t]+@rpath/([^ \t(]+)")
        continue()
    endif()
    set(_name "${CMAKE_MATCH_1}")
    set(_src "${BUILD_LIBS}/${_name}")
    set(_dst "${CACHE_LIBS}/${_name}")
    if(NOT EXISTS "${_src}")
        continue()   # non è una NOSTRA lib (o non è compilata): la cache resta quella che è
    endif()
    if(EXISTS "${_dst}")
        file(TIMESTAMP "${_src}" _ts_src UTC)
        file(TIMESTAMP "${_dst}" _ts_dst UTC)
        if(NOT _ts_src STRGREATER _ts_dst)
            continue()   # la cache è già aggiornata: niente da fare
        endif()
    endif()
    execute_process(COMMAND ${CMAKE_COMMAND} -E copy_if_different "${_src}" "${_dst}.tmp" RESULT_VARIABLE _cprc)
    if(_cprc EQUAL 0)
        execute_process(COMMAND ${CMAKE_COMMAND} -E rename "${_dst}.tmp" "${_dst}" RESULT_VARIABLE _mvr)
        if(_mvr EQUAL 0)
            message(STATUS "cache libs: aggiornata ${_name} (build più recente della cache)")
            math(EXPR _refreshed "${_refreshed} + 1")
        endif()
    endif()
endforeach()