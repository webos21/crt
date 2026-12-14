# The same redistributable bytes feed the native and isolated UI libraries.
function(crtui_cjk_font_source out_source root repository python)
  set(CRTUI_CJK_FONT_DIR "${CMAKE_CURRENT_BINARY_DIR}/crtui-cjk-font")
  if(NOT CRTUI_CJK_FONT_CACHE)
    set(CRTUI_CJK_FONT_CACHE "${CMAKE_BINARY_DIR}/downloads")
  endif()
  set(CRTUI_CJK_FONT_FILE "${CRTUI_CJK_FONT_DIR}/NotoSansCJKkr-Regular.otf")
  set(notice "${CRTUI_CJK_FONT_DIR}/OFL.txt")
  set(recipe "${root}/third_party/noto-sans-cjk/recipe.json")
  set(fetcher "${repository}/tools/fetch_crtui_font.py")
  add_custom_command(OUTPUT "${CRTUI_CJK_FONT_FILE}" "${notice}"
    COMMAND "${python}" "${fetcher}" --recipe "${recipe}"
      --dest "${CRTUI_CJK_FONT_DIR}" --cache "${CRTUI_CJK_FONT_CACHE}"
    DEPENDS "${recipe}" "${fetcher}" "${repository}/tools/fetch_lvgl.py"
    COMMENT "Fetching the verified CRTUI CJK fallback font" VERBATIM)
  set(assembly "${CMAKE_CURRENT_BINARY_DIR}/crtui_cjk_font.S")
  configure_file("${root}/src/cjk_font.S.in" "${assembly}" @ONLY)
  set_source_files_properties("${assembly}" PROPERTIES
    OBJECT_DEPENDS "${CRTUI_CJK_FONT_FILE};${notice}")
  install(FILES "${notice}" DESTINATION share/licenses/noto-sans-cjk COMPONENT crt-ui)
  install(FILES "${recipe}" DESTINATION share/crt/dependencies/noto-sans-cjk COMPONENT crt-ui)
  set(${out_source} "${assembly}" PARENT_SCOPE)
endfunction()
