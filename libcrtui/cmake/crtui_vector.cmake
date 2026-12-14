# Private software asset renderer shared by the in-tree and isolated stages.
function(crtui_add_vector root)
  if(NOT CRTUI_LVGL_VECTOR_SOURCE_LIST)
    message(FATAL_ERROR "The pinned LVGL vector source inventory is missing")
  endif()
  set(sources)
  foreach(relative IN LISTS CRTUI_LVGL_VECTOR_SOURCE_LIST)
    list(APPEND sources "${CRTUI_LVGL_ROOT}/${relative}")
  endforeach()
  set_source_files_properties(${sources} PROPERTIES GENERATED TRUE
    COMPILE_OPTIONS "-w;-fvisibility=hidden")
  add_library(crtui_vector STATIC "${root}/src/vector_image.c" ${sources})
  target_include_directories(crtui_vector PUBLIC "${root}/include"
    PRIVATE "${root}/src/lvgl_conf" "${root}/src/vector_compat" "${CRTUI_LVGL_ROOT}/include" "${CRTUI_LVGL_ROOT}/src/libs/thorvg")
  target_compile_definitions(crtui_vector PRIVATE LV_CONF_INCLUDE_SIMPLE=1 CRTUI_VECTOR_BUILD=1 TVG_STATIC=1)
  target_link_libraries(crtui_vector PUBLIC crtui)
  set_target_properties(crtui_vector PROPERTIES POSITION_INDEPENDENT_CODE ON)
endfunction()
