# Namespace the private renderer's definitions and references inside the
# static crtui archive. The shared library already hides those names.
function(crtui_namespace_lvgl target python llvm_bin script)
  # Ninja does not apply LINK_DEPENDS to a static archive. Make a normal
  # member depend on the post-archive inputs so a script change rearchives it.
  get_target_property(sources ${target} SOURCES)
  list(GET sources 0 member)
  get_filename_component(tool_dir "${script}" DIRECTORY)
  set_property(SOURCE "${member}" APPEND PROPERTY OBJECT_DEPENDS
    "${script}" "${tool_dir}/check_crtui_privacy.py")
  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND "${python}" "${script}" --llvm-bin "${llvm_bin}" --archive "$<TARGET_FILE:${target}>" ${ARGN}
    VERBATIM)
endfunction()
