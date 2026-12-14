# Shared by the in-tree and isolated 05-ui install rules.
set(font_notices "${CRTUI_LVGL_ROOT}/scripts/generators/built_in_font/font_license")
install(FILES "${CRTUI_LVGL_ROOT}/LICENCE.txt"
  DESTINATION share/licenses/lvgl COMPONENT crt-ui)
foreach(component IN ITEMS qrcode barcode lodepng tjpgd thorvg tiny_ttf)
  install(FILES "${CRTUI_LVGL_ROOT}/src/libs/${component}/LICENSE.txt"
    DESTINATION "share/licenses/lvgl/${component}" COMPONENT crt-ui)
endforeach()
install(FILES "${CRTUI_LVGL_ROOT}/src/libs/gif/LICENSE"
  DESTINATION share/licenses/lvgl/gif COMPONENT crt-ui)
install(FILES "${font_notices}/Montserrat/OFL.txt"
  DESTINATION share/licenses/lvgl/Montserrat COMPONENT crt-ui)
install(FILES "${font_notices}/FontAwesome5/LICENSE.txt"
  DESTINATION share/licenses/lvgl/FontAwesome5 COMPONENT crt-ui)
install(FILES "${CMAKE_CURRENT_LIST_DIR}/../third_party/lvgl/recipe.json"
  DESTINATION share/crt/dependencies/lvgl COMPONENT crt-ui)
