cmake_minimum_required(VERSION 3.25)

project(Tempo VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

include(GNUInstallDirs)

option(TEMPO_BUILD_TESTS "Build Tempo test targets" ON)
option(TEMPO_WITH_SYZYGY "Build Tempo with vendored Syzygy/Fathom probing support" OFF)

find_package(Qt6 REQUIRED COMPONENTS Core Sql Widgets Svg)

set(TEMPO_WARNING_FLAGS)
if(MSVC)
  list(APPEND TEMPO_WARNING_FLAGS /W4 /permissive-)
else()
  list(APPEND TEMPO_WARNING_FLAGS -Wall -Wextra -Wpedantic)
endif()

add_library(tempo_core STATIC
  src/core/board.cpp
  src/core/move.cpp
  src/core/movegen.cpp
  src/core/notation.cpp
  src/core/variant.cpp
  src/core/zobrist.cpp
)

target_compile_features(tempo_core PUBLIC cxx_std_17)
target_include_directories(tempo_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_options(tempo_core PRIVATE ${TEMPO_WARNING_FLAGS})

add_library(tempo_engine STATIC
  src/engine/engine.cpp
  src/engine/uci.cpp
  src/engine/cecp.cpp
  src/engine/cecp_parser.cpp
  src/engine/option.cpp
  src/engine/settings_store.cpp
  src/engine/transcript_logger.cpp
)

target_compile_features(tempo_engine PUBLIC cxx_std_17)
target_include_directories(tempo_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_options(tempo_engine PRIVATE ${TEMPO_WARNING_FLAGS})
target_link_libraries(tempo_engine PUBLIC tempo_core Qt6::Core)

# Splits PGN text; openings and whole games are both read with it
add_library(tempo_pgn_reader STATIC
  src/pgn/reader.cpp
)

target_compile_features(tempo_pgn_reader PUBLIC cxx_std_17)
target_include_directories(tempo_pgn_reader PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_options(tempo_pgn_reader PRIVATE ${TEMPO_WARNING_FLAGS})

add_library(tempo_match STATIC
  src/match/clock.cpp
  src/match/adjudication.cpp
  src/match/book.cpp
  src/match/openings.cpp
  src/match/tablebase.cpp
  src/match/game.cpp
)

target_compile_features(tempo_match PUBLIC cxx_std_17)
target_include_directories(tempo_match PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_options(tempo_match PRIVATE ${TEMPO_WARNING_FLAGS})
target_link_libraries(tempo_match PUBLIC tempo_engine tempo_core PRIVATE tempo_pgn_reader)

if(TEMPO_WITH_SYZYGY)
  enable_language(C)

  add_library(tempo_fathom STATIC
    third_party/fathom/tbprobe.c
  )

  target_include_directories(tempo_fathom PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/fathom
  )
  target_compile_options(tempo_fathom PRIVATE ${TEMPO_WARNING_FLAGS})

  target_compile_definitions(tempo_match PRIVATE TEMPO_WITH_SYZYGY=1)
  target_link_libraries(tempo_match PRIVATE tempo_fathom)
endif()

add_library(tempo_pgn STATIC
  src/pgn/drawing.cpp
  src/pgn/game_tree.cpp
  src/pgn/note.cpp
  src/pgn/opening_names.cpp
  src/pgn/pgn.cpp
)

target_compile_features(tempo_pgn PUBLIC cxx_std_17)
target_include_directories(tempo_pgn PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_options(tempo_pgn PRIVATE ${TEMPO_WARNING_FLAGS})
target_link_libraries(tempo_pgn PUBLIC tempo_match tempo_core tempo_pgn_reader)

add_library(tempo_db STATIC
  src/db/game_database.cpp
  src/db/pgn_import.cpp
)

target_compile_features(tempo_db PUBLIC cxx_std_17)
target_include_directories(tempo_db PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_options(tempo_db PRIVATE ${TEMPO_WARNING_FLAGS})
target_link_libraries(tempo_db PUBLIC tempo_pgn tempo_core Qt6::Core PRIVATE Qt6::Sql)

add_library(tempo_tournament STATIC
  src/tournament/schedule.cpp
  src/tournament/state_file.cpp
  src/tournament/stats.cpp
  src/tournament/tournament.cpp
)

target_compile_features(tempo_tournament PUBLIC cxx_std_17)
target_include_directories(tempo_tournament PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_options(tempo_tournament PRIVATE ${TEMPO_WARNING_FLAGS})
target_link_libraries(tempo_tournament PUBLIC tempo_pgn tempo_match tempo_engine tempo_core Qt6::Core)

add_library(tempo_gui_lib STATIC
  src/gui/analysis_worker.cpp
  src/gui/analysis_worker.hpp
  src/gui/clock_text.hpp
  src/gui/engine_support.cpp
  src/gui/engine_support.hpp
  src/gui/game_tab.cpp
  src/gui/game_tab.hpp
  src/gui/game_worker.cpp
  src/gui/game_worker.hpp
  src/gui/icons.cpp
  src/gui/icons.hpp
  src/gui/mainwindow.cpp
  src/gui/game_review.cpp
  src/gui/game_review.hpp
  src/gui/move_rating.cpp
  src/gui/move_rating.hpp
  src/gui/rating_icon.cpp
  src/gui/rating_icon.hpp
  src/gui/chess_text.cpp
  src/gui/chess_text.hpp
  src/gui/mainwindow_database.cpp
  src/gui/mainwindow_notes.cpp
  src/gui/mainwindow_openings.cpp
  src/gui/mainwindow_pgn.cpp
  src/gui/import_worker.cpp
  src/gui/import_worker.hpp
  src/gui/stored_review.cpp
  src/gui/stored_review.hpp
  src/gui/mainwindow_practice.cpp
  src/gui/mainwindow_review.cpp
  src/gui/mainwindow_tabs.cpp
  src/gui/mainwindow_variations.cpp
  src/gui/practice.cpp
  src/gui/practice.hpp
  src/gui/review_worker.cpp
  src/gui/review_worker.hpp
  src/gui/mainwindow_tournament.cpp
  src/gui/mainwindow.hpp
  src/gui/analysis_text.cpp
  src/gui/analysis_text.hpp
  src/gui/settings.cpp
  src/gui/settings.hpp
  src/gui/toggle_switch.cpp
  src/gui/toggle_switch.hpp
  src/gui/tournament_worker.cpp
  src/gui/tournament_worker.hpp
  src/gui/types.hpp
  src/gui/board/board_stage.cpp
  src/gui/board/board_stage.hpp
  src/gui/board/board_widget.cpp
  src/gui/board/board_widget.hpp
  src/gui/board/eval_bar.cpp
  src/gui/board/eval_bar.hpp
  src/gui/board/piece_motion.cpp
  src/gui/board/piece_motion.hpp
  src/gui/board/player_strip.cpp
  src/gui/board/player_strip.hpp
  src/gui/board/asset_search.cpp
  src/gui/board/asset_search.hpp
  src/gui/board/board_theme_registry.cpp
  src/gui/board/board_theme_registry.hpp
  src/gui/board/piece_set_registry.cpp
  src/gui/board/piece_set_registry.hpp
  src/gui/panels/analysis_panel.cpp
  src/gui/panels/analysis_panel.hpp
  src/gui/panels/engine_lines.cpp
  src/gui/panels/engine_lines.hpp
  src/gui/panels/engine_output_panel.cpp
  src/gui/panels/engine_output_panel.hpp
  src/gui/panels/eval_graph.cpp
  src/gui/panels/eval_graph.hpp
  src/gui/panels/game_tab_bar.cpp
  src/gui/panels/game_tab_bar.hpp
  src/gui/panels/move_list_panel.cpp
  src/gui/panels/move_list_panel.hpp
  src/gui/panels/move_text.cpp
  src/gui/panels/move_text.hpp
  src/gui/panels/notes_panel.cpp
  src/gui/panels/notes_panel.hpp
  src/gui/panels/opening_label.cpp
  src/gui/panels/opening_label.hpp
  src/gui/panels/openings_panel.cpp
  src/gui/panels/openings_panel.hpp
  src/gui/panels/practice_card.cpp
  src/gui/panels/practice_card.hpp
  src/gui/panels/review_panel.cpp
  src/gui/panels/review_panel.hpp
  src/gui/panels/tournament_panel.cpp
  src/gui/panels/tournament_panel.hpp
  src/gui/dialogs/database_dialog.cpp
  src/gui/dialogs/save_pgn_dialog.cpp
  src/gui/dialogs/database_dialog.hpp
  src/gui/dialogs/engine_manager_dialog.cpp
  src/gui/dialogs/engine_manager_dialog.hpp
  src/gui/dialogs/game_details_dialog.cpp
  src/gui/dialogs/game_details_dialog.hpp
  src/gui/dialogs/new_game_dialog.cpp
  src/gui/dialogs/new_game_dialog.hpp
  src/gui/dialogs/new_tournament_dialog.cpp
  src/gui/dialogs/new_tournament_dialog.hpp
  src/gui/dialogs/preferences_dialog.cpp
  src/gui/dialogs/preferences_dialog.hpp
  src/gui/dialogs/position_editor_dialog.cpp
  src/gui/dialogs/position_editor_dialog.hpp
)

target_compile_features(tempo_gui_lib PUBLIC cxx_std_17)
target_include_directories(tempo_gui_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_options(tempo_gui_lib PRIVATE ${TEMPO_WARNING_FLAGS})
target_link_libraries(tempo_gui_lib PUBLIC tempo_db tempo_tournament tempo_pgn tempo_match tempo_engine tempo_core Qt6::Core Qt6::Widgets Qt6::Svg)

add_executable(tempo_gui
  src/gui/assets.qrc
  src/gui/ui.qrc
  src/gui/main.cpp
)

target_compile_options(tempo_gui PRIVATE ${TEMPO_WARNING_FLAGS})
target_link_libraries(tempo_gui PRIVATE tempo_gui_lib)

add_executable(tempo_cli
  src/cli/main.cpp
  src/cli/run_model.cpp
)

target_compile_features(tempo_cli PRIVATE cxx_std_17)
target_include_directories(tempo_cli PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/src
  ${CMAKE_CURRENT_SOURCE_DIR}/third_party/ftxui/include
)
target_compile_options(tempo_cli PRIVATE ${TEMPO_WARNING_FLAGS})
set_target_properties(tempo_cli PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_link_libraries(tempo_cli PRIVATE tempo_tournament)

# The terminal app uses termios and poll, so there is no Windows build of it
if(UNIX)
  find_package(Threads REQUIRED)

  add_library(tempo_tui_lib STATIC
    src/tui/app.cpp
    src/tui/app_draw.cpp
    src/tui/engine_choice.cpp
    src/tui/engine_session.cpp
    src/tui/evaluation.cpp
    src/tui/game_record.cpp
    src/tui/images.cpp
    src/tui/terminal.cpp
  )

  target_compile_features(tempo_tui_lib PUBLIC cxx_std_17)
  target_include_directories(tempo_tui_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
  target_compile_options(tempo_tui_lib PRIVATE ${TEMPO_WARNING_FLAGS})
  set_target_properties(tempo_tui_lib PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
  target_link_libraries(tempo_tui_lib PUBLIC tempo_pgn tempo_engine tempo_core Qt6::Core Threads::Threads)

  add_executable(tempo_tui src/tui/main.cpp)
  target_compile_options(tempo_tui PRIVATE ${TEMPO_WARNING_FLAGS})
  set_target_properties(tempo_tui PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
  target_link_libraries(tempo_tui PRIVATE tempo_tui_lib)

  install(TARGETS tempo_tui RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()

set(TEMPO_GUI_RUNTIME_ASSET_DIR "$<TARGET_FILE_DIR:tempo_gui>/assets")
add_custom_command(TARGET tempo_gui POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory "${TEMPO_GUI_RUNTIME_ASSET_DIR}"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/assets/LILA_COPYING.md" "${TEMPO_GUI_RUNTIME_ASSET_DIR}/LILA_COPYING.md"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/assets/piece" "${TEMPO_GUI_RUNTIME_ASSET_DIR}/piece"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/assets/board" "${TEMPO_GUI_RUNTIME_ASSET_DIR}/board"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/assets/sound" "${TEMPO_GUI_RUNTIME_ASSET_DIR}/sound"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/assets/font" "${TEMPO_GUI_RUNTIME_ASSET_DIR}/font"
)

install(TARGETS tempo_gui
  BUNDLE DESTINATION .
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(DIRECTORY
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/piece"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/board"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/sound"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/font"
  DESTINATION ${CMAKE_INSTALL_DATADIR}/tempo/assets
)
install(FILES
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/LILA_COPYING.md"
  DESTINATION ${CMAKE_INSTALL_DATADIR}/tempo/assets
)

add_executable(tempo_mock_engine
  tests/mock_engine/main.cpp
)

target_compile_features(tempo_mock_engine PRIVATE cxx_std_17)
target_compile_options(tempo_mock_engine PRIVATE ${TEMPO_WARNING_FLAGS})
target_include_directories(tempo_mock_engine PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(tempo_mock_engine PRIVATE tempo_core)

add_executable(tempo_gui_asset_smoke
  tests/gui_asset_smoke.cpp
)

target_compile_options(tempo_gui_asset_smoke PRIVATE ${TEMPO_WARNING_FLAGS})
target_link_libraries(tempo_gui_asset_smoke PRIVATE tempo_gui_lib)

if(TEMPO_BUILD_TESTS)
  find_package(GTest QUIET)
  if(NOT GTest_FOUND)
    include(FetchContent)

    FetchContent_Declare(
      googletest
      GIT_REPOSITORY https://github.com/google/googletest.git
      GIT_TAG v1.14.0
    )

    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
  endif()

  enable_testing()

  include(GoogleTest)

  add_executable(tempo_tests
    src/cli/run_model.cpp
    tests/test_adjudication.cpp
    tests/test_cli.cpp
    tests/test_main.cpp
    tests/test_board.cpp
    tests/test_book.cpp
    tests/test_cecp.cpp
    tests/test_clock.cpp
    tests/test_database.cpp
    tests/test_game.cpp
    tests/test_movegen.cpp
    tests/test_notation.cpp
    tests/test_perft.cpp
    tests/test_pgn.cpp
    tests/test_stats.cpp
    tests/test_tournament.cpp
    tests/test_uci.cpp
  )

  target_compile_features(tempo_tests PRIVATE cxx_std_17)
  target_compile_options(tempo_tests PRIVATE ${TEMPO_WARNING_FLAGS})
  target_compile_definitions(tempo_tests PRIVATE TEMPO_TEST_BINARY_DIR="${CMAKE_BINARY_DIR}")
  target_link_libraries(tempo_tests PRIVATE tempo_db tempo_tournament tempo_pgn tempo_match tempo_engine Qt6::Core GTest::gtest)
  add_dependencies(tempo_tests tempo_mock_engine)

  if(UNIX)
    target_sources(tempo_tests PRIVATE tests/test_tui_engine.cpp tests/test_tui_game.cpp)
    target_link_libraries(tempo_tests PRIVATE tempo_tui_lib)

    find_package(Python3 COMPONENTS Interpreter)
    if(Python3_FOUND)
      add_test(NAME TerminalApp
        COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_tui.py ${CMAKE_BINARY_DIR}
      )
    endif()
  endif()

  gtest_discover_tests(tempo_tests)

  add_executable(tempo_gui_board_input_smoke
    tests/gui_board_input_smoke.cpp
  )

  target_compile_options(tempo_gui_board_input_smoke PRIVATE ${TEMPO_WARNING_FLAGS})
  target_link_libraries(tempo_gui_board_input_smoke PRIVATE tempo_gui_lib)

  find_package(Qt6 REQUIRED COMPONENTS Test)
  add_executable(tempo_gui_tests
    src/gui/assets.qrc
    src/gui/ui.qrc
    tests/gui_tests.cpp
  )
  target_compile_options(tempo_gui_tests PRIVATE ${TEMPO_WARNING_FLAGS})
  target_compile_definitions(tempo_gui_tests PRIVATE TEMPO_TEST_BINARY_DIR="${CMAKE_BINARY_DIR}" TEMPO_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
  add_dependencies(tempo_gui_tests tempo_mock_engine)
  target_link_libraries(tempo_gui_tests PRIVATE tempo_gui_lib GTest::gtest Qt6::Test)
  gtest_discover_tests(tempo_gui_tests DISCOVERY_MODE PRE_TEST)

  add_test(NAME GuiBoardInputSmoke COMMAND tempo_gui_board_input_smoke)
  set_tests_properties(GuiBoardInputSmoke PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
