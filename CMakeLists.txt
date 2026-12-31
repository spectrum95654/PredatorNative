cmake_minimum_required(VERSION 3.21)
project(PredatorNative VERSION 0.6.96 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
option(PREDATOR_PROTOCOL_TESTS_ONLY "Build portable protocol tests only" OFF)
option(PREDATOR_BUILD_TESTS "Build independent test executables" OFF)
if(PREDATOR_PROTOCOL_TESTS_ONLY)
  set(PREDATOR_BUILD_TESTS ON)
endif()
# Set native compiler options before creating any targets (including tests).
if(NOT PREDATOR_PROTOCOL_TESTS_ONLY)
  if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT CMAKE_GENERATOR_PLATFORM STREQUAL "x64")
    message(FATAL_ERROR "Use Visual Studio 2022 generator with -A x64 (AMD64 only).")
  endif()
  add_compile_definitions(UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00)
endif()
if(MSVC)
  add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/W4> $<$<COMPILE_LANGUAGE:CXX>:/permissive-> $<$<COMPILE_LANGUAGE:CXX>:/utf-8>)
  add_compile_options($<$<AND:$<CONFIG:Release>,$<COMPILE_LANGUAGE:CXX>>:/Gy> $<$<AND:$<CONFIG:Release>,$<COMPILE_LANGUAGE:CXX>>:/Gw>)
  add_link_options($<$<CONFIG:Release>:/OPT:REF> $<$<CONFIG:Release>:/OPT:ICF> /DYNAMICBASE /NXCOMPAT /HIGHENTROPYVA)
endif()
configure_file(apps/common/predator_version.hpp.in generated/predator_version.hpp @ONLY)
add_library(predator_protocol STATIC src/protocol/protocol.cpp src/protocol/lighting_protocol.cpp src/protocol/config_protocol.cpp src/protocol/power_protocol.cpp src/protocol/osd_protocol.cpp src/protocol/input_protocol.cpp)
target_include_directories(predator_protocol PUBLIC include)
add_library(predator_rgb_preferences STATIC apps/PredatorRGB/rgb_preferences.cpp)
target_include_directories(predator_rgb_preferences PUBLIC apps/PredatorRGB)
target_link_libraries(predator_rgb_preferences PUBLIC predator_protocol)
foreach(name events controller)
  add_library(predator_${name} STATIC src/core/${name}.cpp)
  target_include_directories(predator_${name} PUBLIC include)
endforeach()
target_link_libraries(predator_events PUBLIC predator_protocol)
target_link_libraries(predator_controller PUBLIC predator_events predator_protocol)
include(FetchContent)
FetchContent_Declare(GDIEngine
  GIT_REPOSITORY https://github.com/spectrum95654/GDIEngine.git
  GIT_TAG main
  GIT_SHALLOW TRUE
  GIT_PROGRESS FALSE)
if(PREDATOR_PROTOCOL_TESTS_ONLY)
  FetchContent_GetProperties(GDIEngine)
  if(NOT gdiengine_POPULATED)
    FetchContent_Populate(GDIEngine)
  endif()
  set(PREDATOR_GDI_HEADER_DIR "${gdiengine_SOURCE_DIR}/include")
else()
  set(GDI_ENGINE_MODULES "controls;chart;predator_widgets;color_picker;curve;toast;window;action_buttons;input;widgets;popup;grid;list_icons;list_widgets;dialog;composite" CACHE STRING "" FORCE)
  set(GDI_ENGINE_BUILD_STUDIO OFF CACHE BOOL "" FORCE)
  set(GDI_ENGINE_TESTS OFF CACHE BOOL "" FORCE)
  set(GDI_ENGINE_QUICK_TESTS OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(GDIEngine)
  get_target_property(_predator_gdi_type GDIEngine TYPE)
  if(NOT _predator_gdi_type STREQUAL "STATIC_LIBRARY")
    message(FATAL_ERROR "GDIEngine must be linked as a static library.")
  endif()
  set(PREDATOR_GDI_HEADER_DIR "${gdiengine_SOURCE_DIR}/include")
endif()
# Track the required engine API explicitly; fail with a useful message on an older engine.
file(READ "${PREDATOR_GDI_HEADER_DIR}/GDIDropdown.hpp" _predator_dropdown_header)
file(READ "${PREDATOR_GDI_HEADER_DIR}/GDIPredator.hpp" _predator_icons_header)
file(READ "${PREDATOR_GDI_HEADER_DIR}/GDIComposite.hpp" _predator_composite_header)
file(READ "${PREDATOR_GDI_HEADER_DIR}/GDIListModel.hpp" _predator_list_header)
file(READ "${PREDATOR_GDI_HEADER_DIR}/GDIList.hpp" _predator_list_widgets_header)
file(READ "${PREDATOR_GDI_HEADER_DIR}/GDIWindow.hpp" _predator_window_header)
file(READ "${PREDATOR_GDI_HEADER_DIR}/GDIEngine.hpp" _predator_glyph_header)
file(READ "${PREDATOR_GDI_HEADER_DIR}/GDIPopup.hpp" _predator_popup_header)
file(READ "${PREDATOR_GDI_HEADER_DIR}/GDIUI.hpp" _predator_ui_header)
file(READ "${PREDATOR_GDI_HEADER_DIR}/GDICanvas.hpp" _predator_canvas_header)
file(READ "${PREDATOR_GDI_HEADER_DIR}/GDIToast.hpp" _predator_toast_header)
if(NOT _predator_icons_header MATCHES "LevelHighest" OR NOT _predator_dropdown_header MATCHES "set_dropdown_item_tone" OR NOT _predator_canvas_header MATCHES "class PaintCanvas" OR NOT _predator_canvas_header MATCHES "void frame" OR NOT _predator_window_header MATCHES "set_right_text" OR NOT _predator_glyph_header MATCHES "NightLight,[ \t\r\n]*Leaf" OR NOT _predator_composite_header MATCHES "create_slider_row" OR NOT _predator_list_header MATCHES "reconcile_list_rows" OR NOT _predator_list_widgets_header MATCHES "paint_list_row" OR NOT _predator_list_widgets_header MATCHES "measure_list_row" OR NOT _predator_popup_header MATCHES "popup_context_menu_compact" OR NOT _predator_ui_header MATCHES "hardware_palette" OR NOT _predator_toast_header MATCHES "show_battery_source" OR NOT _predator_glyph_header MATCHES "void fill\\(")
  message(FATAL_ERROR "PredatorNative 0.6.96 requires GDIEngine 0.9.34 or compatible with dropdown item tones.")
endif()
unset(_predator_dropdown_header)
unset(_predator_icons_header)
unset(_predator_composite_header)
unset(_predator_list_header)
unset(_predator_list_widgets_header)
unset(_predator_window_header)
unset(_predator_glyph_header)
unset(_predator_popup_header)
unset(_predator_ui_header)
unset(_predator_canvas_header)
unset(_predator_toast_header)
# Lógica portable de la aplicación: la comparten el programa y las pruebas.
add_library(predator_models STATIC
  apps/PredatorRGB/restore_plan.cpp
  apps/PredatorRGB/rgb_queue.cpp
  apps/PredatorSettings/audio/audio_display_model.cpp
  apps/PredatorSettings/audio/spatial/spatial_audio_model.cpp
  apps/PredatorSettings/controls/panel/brightness_model.cpp
  apps/PredatorSettings/controls/performance/collector/gpu/gpu_model.cpp
  apps/PredatorSettings/controls/windows/modes/night_light_model.cpp
  apps/PredatorSettings/cooling/thermal/thermal_model.cpp
  apps/PredatorSettings/cpu/cpu_presets.cpp
  apps/PredatorSettings/hotkeys/hotkeys_model.cpp
  apps/PredatorSettings/preferences/preferences_model.cpp
  apps/PredatorSettings/system/calibration/calibration_confirm.cpp
  apps/PredatorSettings/system/settings/settings_model.cpp
  apps/PredatorSettings/controls/devices/core/device_core.cpp)
target_include_directories(predator_models PUBLIC include apps/PredatorSettings apps/PredatorRGB
  PRIVATE "${PREDATOR_GDI_HEADER_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(predator_models PUBLIC predator_protocol predator_rgb_preferences)
if(PREDATOR_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
if(PREDATOR_PROTOCOL_TESTS_ONLY)
  return()
endif()
# module(<carpeta> <nombre>) crea predator_<nombre> desde src/<carpeta>/<nombre>.cpp
function(module group name)
  add_library(predator_${name} STATIC src/${group}/${name}.cpp)
  target_include_directories(predator_${name} PUBLIC include)
endfunction()
add_library(predator_wmi STATIC src/wmi/worker.cpp src/wmi/session.cpp src/wmi/events.cpp src/wmi/acer.cpp)
target_include_directories(predator_wmi PUBLIC include)
target_link_libraries(predator_wmi PUBLIC wbemuuid ole32 oleaut32)
module(core platform)
module(input hid)
target_link_libraries(predator_hid PUBLIC predator_protocol hid setupapi)
module(power profiles)
target_link_libraries(predator_profiles PUBLIC predator_hid predator_platform)
module(input buttons)
target_link_libraries(predator_buttons PUBLIC predator_hid)
module(power fans)
target_link_libraries(predator_fans PUBLIC predator_platform predator_protocol predator_wmi)
module(power sensors)
target_link_libraries(predator_sensors PUBLIC predator_platform predator_wmi predator_protocol)
module(devices graphics)
target_link_libraries(predator_graphics PUBLIC predator_wmi)
foreach(item devices/mux power/battery/battery devices/usb devices/display lighting/keyboard/keyboard)
  get_filename_component(group ${item} DIRECTORY)
  get_filename_component(name ${item} NAME)
  module(${group} ${name})
  target_link_libraries(predator_${name} PUBLIC predator_platform predator_wmi predator_protocol)
endforeach()
target_link_libraries(predator_mux PUBLIC predator_graphics)
target_link_libraries(predator_battery PUBLIC setupapi)
target_link_libraries(predator_keyboard PUBLIC predator_hid)
module(lighting lighting)
target_link_libraries(predator_lighting PUBLIC predator_platform predator_protocol hid setupapi)
module(devices/audio audio)
target_link_libraries(predator_audio PUBLIC ole32 user32)
module(input touchpad)
target_link_libraries(predator_touchpad PUBLIC predator_events predator_wmi predator_platform advapi32 user32)
add_library(predator_session STATIC src/core/session_monitor.cpp)
target_include_directories(predator_session PUBLIC include)
target_link_libraries(predator_session PUBLIC predator_events wtsapi32 user32)
module(core activation)
target_link_libraries(predator_activation PUBLIC user32)
target_link_libraries(predator_keyboard PUBLIC predator_events user32)
target_link_libraries(predator_controller PUBLIC predator_buttons predator_profiles predator_keyboard predator_audio predator_touchpad predator_session predator_activation)
target_sources(predator_controller PRIVATE src/core/runtime/runtime.cpp)

enable_language(RC)
configure_file(apps/common/version.rc.in generated/version.rc @ONLY)
# On-demand UI sessions adapted from EliteHotkeys; the resident host never opens them.
add_library(predator_controls STATIC)
target_compile_features(predator_controls PRIVATE cxx_std_20)
target_include_directories(predator_controls PRIVATE apps/PredatorSettings)
target_link_libraries(predator_controls PUBLIC ole32 oleaut32 propsys runtimeobject windowsapp user32 pdh dxgi gdi32 predator_audio)
add_executable(PredatorNative WIN32 "${CMAKE_CURRENT_BINARY_DIR}/generated/version.rc" apps/PredatorSettings/app.rc apps/PredatorSettings/main.cpp)
target_include_directories(PredatorNative PRIVATE apps/PredatorRGB apps/PredatorSettings "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(PredatorNative PRIVATE GDIEngine predator_controls predator_rgb_preferences predator_controller predator_lighting predator_keyboard predator_mux predator_battery predator_usb predator_display predator_fans predator_sensors predator_platform predator_wmi user32 gdi32 shell32 comctl32 dwmapi taskschd advapi32 powrprof bcrypt uuid setupapi comdlg32 cfgmgr32 bthprops iphlpapi ws2_32)

# C++/WinRT needs C++20 here, like the radio sources: mixing coroutine ABIs fails to link.
add_library(predator_bluetooth STATIC apps/PredatorSettings/controls/bluetooth/bluetooth_popup.cpp
  apps/PredatorSettings/controls/wifi/wifi_data.cpp
  apps/PredatorSettings/controls/wifi/wifi_popup.cpp)
target_compile_features(predator_bluetooth PRIVATE cxx_std_20)
target_include_directories(predator_bluetooth PRIVATE apps/PredatorSettings)
target_link_libraries(predator_bluetooth PUBLIC GDIEngine windowsapp setupapi ole32 bthprops wlanapi shell32 iphlpapi ws2_32)
target_link_libraries(predator_bluetooth PRIVATE predator_controls)
target_link_libraries(PredatorNative PRIVATE predator_bluetooth)

gdi_engine_enable_color_picker(PredatorNative)

target_link_libraries(PredatorNative PRIVATE predator_models)
target_link_libraries(predator_controls PUBLIC predator_models)

target_sources(predator_audio PRIVATE
  src/devices/audio/mic_device_monitor.cpp)
target_sources(predator_battery PRIVATE
  src/power/battery/battery_telemetry.cpp)
target_sources(predator_keyboard PRIVATE
  src/lighting/keyboard/lock_keys.cpp)
target_sources(predator_wmi PRIVATE
  src/wmi/values.cpp)
target_sources(predator_controller PRIVATE
  src/core/runtime/runtime_listener.cpp
  src/core/runtime/runtime_messages.cpp)

# Fuentes de la aplicación y de sus controles, ordenadas por carpeta.
target_sources(PredatorNative PRIVATE
  apps/PredatorSettings/app/app.cpp
  apps/PredatorSettings/app/shutdown.cpp
  apps/PredatorSettings/app/cooling_actions.cpp
  apps/PredatorSettings/app/preferences_transfer.cpp
  apps/PredatorSettings/app/lighting/keyboard_timer.cpp
  apps/PredatorSettings/app/lighting/lighting_apply.cpp
  apps/PredatorSettings/app/lighting/lighting_color.cpp
  apps/PredatorSettings/app/lighting/lighting_page.cpp
  apps/PredatorSettings/app/lighting/lights_restore.cpp
  apps/PredatorSettings/app/messages/on_close.cpp
  apps/PredatorSettings/app/messages/on_commands.cpp
  apps/PredatorSettings/app/messages/on_drawing.cpp
  apps/PredatorSettings/app/messages/on_focus.cpp
  apps/PredatorSettings/app/messages/on_header.cpp
  apps/PredatorSettings/app/messages/on_input.cpp
  apps/PredatorSettings/app/messages/on_power_timers.cpp
  apps/PredatorSettings/app/messages/on_services.cpp
  apps/PredatorSettings/app/messages/on_visibility.cpp
  apps/PredatorSettings/app/messages/window_proc.cpp
  apps/PredatorSettings/app/window/navigation.cpp
  apps/PredatorSettings/app/window/widgets.cpp
  apps/PredatorSettings/app/window/window.cpp
  apps/PredatorSettings/app/window/window_layout.cpp
  apps/PredatorSettings/audio/advanced/advanced_audio.cpp
  apps/PredatorSettings/audio/advanced/audio_popup.cpp
  apps/PredatorSettings/audio/advanced/audio_session.cpp
  apps/PredatorSettings/audio/advanced/audio_worker.cpp
  apps/PredatorSettings/audio/spatial/spatial_audio.cpp
  apps/PredatorSettings/controls/devices/sources/network/network_devices.cpp
  apps/PredatorSettings/controls/devices/sources/peripherals/peripheral_devices.cpp
  apps/PredatorSettings/controls/devices/sources/pnp/device_properties.cpp
  apps/PredatorSettings/controls/devices/sources/pnp/pnp_devices.cpp
  apps/PredatorSettings/controls/devices/view/events/device_events.cpp
  apps/PredatorSettings/controls/devices/view/grid/device_grid.cpp
  apps/PredatorSettings/controls/devices/view/model/device_rows.cpp
  apps/PredatorSettings/controls/devices/view/window/device_window.cpp
  apps/PredatorSettings/controls/panel/controls_display_brightness.cpp
  apps/PredatorSettings/controls/panel/controls_layout.cpp
  apps/PredatorSettings/controls/panel/controls_messages.cpp
  apps/PredatorSettings/controls/panel/controls_modes.cpp
  apps/PredatorSettings/modes/modes_apply.cpp
  apps/PredatorSettings/modes/modes_editor.cpp
  apps/PredatorSettings/controls/panel/controls_modules.cpp
  apps/PredatorSettings/controls/panel/controls_panel.cpp
  apps/PredatorSettings/controls/panel/controls_state.cpp
  apps/PredatorSettings/controls/panel/controls_taskbar_power.cpp
  apps/PredatorSettings/controls/panel/controls_windows_toggles.cpp
  apps/PredatorSettings/controls/performance/collector/cpu/processor_usage.cpp
  apps/PredatorSettings/controls/performance/collector/io/io_counters.cpp
  apps/PredatorSettings/controls/performance/collector/processes/top_processes.cpp
  apps/PredatorSettings/controls/performance/collector/sample/collector_sample.cpp
  apps/PredatorSettings/controls/performance/view/paint/canvas.cpp
  apps/PredatorSettings/controls/performance/view/paint/formatting.cpp
  apps/PredatorSettings/controls/performance/view/paint/io_footer.cpp
  apps/PredatorSettings/controls/performance/view/paint/paint.cpp
  apps/PredatorSettings/controls/performance/view/paint/process_list.cpp
  apps/PredatorSettings/controls/performance/view/paint/processor_cards.cpp
  apps/PredatorSettings/controls/performance/view/window/popup_window.cpp
  apps/PredatorSettings/controls/windows/toggles/windows_toggles.cpp
  apps/PredatorSettings/cooling/panel/controls/cooling_controls.cpp
  apps/PredatorSettings/cooling/panel/history/cooling_history.cpp
  apps/PredatorSettings/cooling/panel/paint/cooling_paint.cpp
  apps/PredatorSettings/cooling/panel/requests/cooling_requests.cpp
  apps/PredatorSettings/cooling/panel/state/cooling_state.cpp
  apps/PredatorSettings/cooling/panel/window/cooling_window.cpp
  apps/PredatorSettings/cooling/history_graph.cpp
  apps/PredatorSettings/cooling/thermal/thermal_commands.cpp
  apps/PredatorSettings/cooling/thermal/thermal_layout.cpp
  apps/PredatorSettings/cooling/thermal/thermal_panel.cpp
  apps/PredatorSettings/cooling/thermal/thermal_popup.cpp
  apps/PredatorSettings/cooling/thermal/thermal_runtime.cpp
  apps/PredatorSettings/cooling/thermal/thermal_state.cpp
  apps/PredatorSettings/cooling/thermal/thermal_view.cpp
  apps/PredatorSettings/cpu/energy/panel/layout/energy_layout.cpp
  apps/PredatorSettings/cpu/energy/panel/paint/energy_paint.cpp
  apps/PredatorSettings/cpu/energy/panel/profiles/energy_profiles.cpp
  apps/PredatorSettings/cpu/energy/panel/validate/energy_issue.cpp
  apps/PredatorSettings/cpu/energy/panel/values/energy_values.cpp
  apps/PredatorSettings/cpu/energy/panel/window/energy_window.cpp
  apps/PredatorSettings/cpu/energy/plan/apply/plan_apply.cpp
  apps/PredatorSettings/cpu/energy/plan/identifiers/plan_ids.cpp
  apps/PredatorSettings/cpu/energy/plan/read/plan_read.cpp
  apps/PredatorSettings/cpu/cpu_power.cpp
  apps/PredatorSettings/hotkeys/battery_osd.cpp
  apps/PredatorSettings/hotkeys/hotkeys_panel.cpp
  apps/PredatorSettings/hotkeys/hotkeys_task.cpp
  apps/PredatorSettings/hotkeys/turbo_oc/turbo_oc.cpp
  apps/PredatorSettings/hotkeys/turbo_oc/turbo_oc_logic.cpp
  apps/PredatorSettings/hotkeys/host/hotkeys_host.cpp
  apps/PredatorSettings/hotkeys/host/hotkeys_host_types.cpp
  apps/PredatorSettings/hotkeys/host/hotkeys_menu.cpp
  apps/PredatorSettings/hotkeys/host/hotkeys_power.cpp
  apps/PredatorSettings/hotkeys/host/hotkeys_tray_thermal.cpp
  apps/PredatorSettings/hotkeys/host/hotkeys_window_proc.cpp
  apps/PredatorSettings/preferences/preferences_store.cpp
  apps/PredatorSettings/system/credits_panel.cpp
  apps/PredatorSettings/system/hardware_card.cpp
  apps/PredatorSettings/system/info/common/info_format.cpp
  apps/PredatorSettings/system/info/display/screen_info.cpp
  apps/PredatorSettings/system/info/graphics/graphics_info.cpp
  apps/PredatorSettings/system/info/memory/memory_info.cpp
  apps/PredatorSettings/system/info/processor/processor_info.cpp
  apps/PredatorSettings/system/info/read_info.cpp
  apps/PredatorSettings/system/info/storage/storage_info.cpp
  apps/PredatorSettings/system/calibration/calibration_dialog.cpp
  apps/PredatorSettings/system/settings/settings_hardware.cpp
  apps/PredatorSettings/system/settings/settings_layout.cpp
  apps/PredatorSettings/system/settings/settings_panel.cpp
  apps/PredatorSettings/system/settings/settings_panel_types.cpp
  apps/PredatorSettings/system/settings/settings_window_proc.cpp
  apps/PredatorSettings/ui/dark_ui.cpp
  apps/PredatorSettings/ui/ui_status.cpp
  apps/PredatorSettings/ui/windows_theme.cpp
  apps/common/task_scheduler.cpp)
target_sources(predator_controls PRIVATE
  apps/PredatorSettings/controls/connectivity/audio/audio.cpp
  apps/PredatorSettings/controls/connectivity/audio/audio_callback.cpp
  apps/PredatorSettings/controls/connectivity/audio/audio_device_info.cpp
  apps/PredatorSettings/controls/connectivity/audio/audio_refresh.cpp
  apps/PredatorSettings/controls/connectivity/audio/audio_selection.cpp
  apps/PredatorSettings/controls/connectivity/audio/audio_volume.cpp
  apps/PredatorSettings/controls/connectivity/radio/radio.cpp
  apps/PredatorSettings/controls/connectivity/radio/radio_async.cpp
  apps/PredatorSettings/controls/performance/collector/gpu/gpu_telemetry.cpp
  apps/PredatorSettings/controls/windows/system_actions/system_actions.cpp
  apps/PredatorSettings/controls/windows/system_actions/dynamic_refresh.cpp)

# Require elevation for the Acer WMI configuration interface.
if(MSVC)
  target_link_options(PredatorNative PRIVATE "/MANIFESTUAC:level='requireAdministrator' uiAccess='false'")
endif()

# Installer embeds the exact executable generated by this configuration.
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/setup-$<CONFIG>.rc"
  COMMAND ${CMAKE_COMMAND} "-DAPP=$<TARGET_FILE:PredatorNative>" "-DICON=${CMAKE_CURRENT_SOURCE_DIR}/apps/PredatorSettings/app.ico" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/setup-$<CONFIG>.rc" -P "${CMAKE_CURRENT_SOURCE_DIR}/apps/Installer/embed.cmake"
  DEPENDS PredatorNative "${CMAKE_CURRENT_SOURCE_DIR}/apps/Installer/embed.cmake" "${CMAKE_CURRENT_SOURCE_DIR}/apps/PredatorSettings/app.ico" VERBATIM)
add_executable(PredatorNative_Setup_x64 WIN32 "${CMAKE_CURRENT_BINARY_DIR}/generated/version.rc" "${CMAKE_CURRENT_BINARY_DIR}/setup-$<CONFIG>.rc")
target_sources(PredatorNative_Setup_x64 PRIVATE
  apps/Installer/setup/setup.cpp
  apps/Installer/setup/setup_install.cpp
  apps/Installer/setup/setup_system.cpp
  apps/Installer/setup/setup_types.cpp
  apps/Installer/setup/setup_window.cpp
  apps/common/task_scheduler.cpp)
add_dependencies(PredatorNative_Setup_x64 PredatorNative)
target_include_directories(PredatorNative_Setup_x64 PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(PredatorNative_Setup_x64 PRIVATE GDIEngine user32 gdi32 comctl32 shell32 ole32 oleaut32 taskschd advapi32 uuid)
target_link_options(PredatorNative_Setup_x64 PRIVATE "/MANIFESTUAC:level='requireAdministrator' uiAccess='false'")
