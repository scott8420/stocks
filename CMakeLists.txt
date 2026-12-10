cmake_minimum_required(VERSION 3.20)
project(stocks VERSION 0.4.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

find_package(PkgConfig REQUIRED)
pkg_check_modules(GTKMM REQUIRED gtkmm-4.0)
pkg_check_modules(SOUP  REQUIRED libsoup-3.0)
find_package(spdlog REQUIRED)

# -- stocks_model: the GTK-free layer ------------------------------------------
# No gtkmm on this library's link line, BY DESIGN: a stray UI include under
# model/ fails to compile, so the seam is enforced by the build graph and the
# model stays headless-testable (Cairn: docs/two-layer-seam.md).
add_library(stocks_model STATIC
    src/model/Quote.cpp       # Yahoo's chart JSON -> Series; ranges; the URL; symbols
    src/model/Watchlist.cpp   # the store + its undoable verbs + the saved file
    src/model/Format.cpp      # every number and time the UI shows
    src/model/Demo.cpp        # offline quotes in Yahoo's shape (--demo)
    src/model/Look.cpp        # tints, hues, the stylesheet checks
    src/model/Snapshot.cpp    # the file the quick-settings tile reads
    src/model/Shortcuts.cpp   # the one list of keys (App wires, the dialog shows)
)
target_include_directories(stocks_model PUBLIC include)
target_include_directories(stocks_model PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party)

# -- headless selftest ------------------------------------------------------------
add_executable(stocks_selftest src/model/selftest.cpp)
target_link_libraries(stocks_selftest PRIVATE stocks_model)
target_compile_definitions(stocks_selftest PRIVATE STOCKS_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
                                                 STOCKS_BINARY_DIR="${CMAKE_CURRENT_BINARY_DIR}")

# -- resources (gresource): the skin + icons compiled into the binary --------------
find_program(GLIB_COMPILE_RESOURCES glib-compile-resources REQUIRED)
set(STOCKS_GRESOURCE_XML "${CMAKE_CURRENT_SOURCE_DIR}/resources/stocks.gresource.xml")
set(STOCKS_RESOURCES_C   "${CMAKE_CURRENT_BINARY_DIR}/stocks-resources.c")
file(GLOB STOCKS_RESOURCE_FILES
     "${CMAKE_CURRENT_SOURCE_DIR}/resources/*.css"
     "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/scalable/apps/*.svg")
add_custom_command(
    OUTPUT  "${STOCKS_RESOURCES_C}"
    COMMAND "${GLIB_COMPILE_RESOURCES}"
            --target "${STOCKS_RESOURCES_C}"
            --generate-source
            --c-name stocks_resources
            stocks.gresource.xml
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/resources"
    DEPENDS "${STOCKS_GRESOURCE_XML}" ${STOCKS_RESOURCE_FILES}
    COMMENT "Compiling gresource bundle (stocks-resources.c)"
    VERBATIM)

# -- stocks: the GTK app ------------------------------------------------------------
add_executable(stocks
    ${STOCKS_RESOURCES_C}
    src/main.cpp
    src/App.cpp
    src/Look.cpp
    src/Shell.cpp
    src/Shell_zones.cpp
    src/Shell_bindings.cpp
    src/Shell_handlers.cpp
    src/Shell_helpers.cpp
    src/QuoteService.cpp
    src/Chart.cpp
    src/Sparkline.cpp
    src/Ticker.cpp
    src/PreferencesDialog.cpp
    src/AboutWindow.cpp
    src/ShortcutsDialog.cpp
    src/Registry.cpp
    src/Log.cpp
)
target_include_directories(stocks PRIVATE include ${GTKMM_INCLUDE_DIRS} ${SOUP_INCLUDE_DIRS})
target_link_libraries(stocks     PRIVATE ${GTKMM_LIBRARIES} ${SOUP_LIBRARIES} stocks_model spdlog::spdlog)
target_link_directories(stocks   PRIVATE ${GTKMM_LIBRARY_DIRS} ${SOUP_LIBRARY_DIRS})
target_compile_options(stocks    PRIVATE ${GTKMM_CFLAGS_OTHER} ${SOUP_CFLAGS_OTHER})
