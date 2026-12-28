# Check the whole default graph on every find_package, before creating targets.
# A partially copied prefix cannot supply even the default SDK.
set(_cgpui_archives "@ARCHIVES@")
foreach(_cgpui_relative IN LISTS _cgpui_archives)
  set(_cgpui_archive "${_cgpui_prefix}/${_cgpui_relative}")
  if(NOT EXISTS "${_cgpui_archive}" OR IS_DIRECTORY "${_cgpui_archive}" OR IS_SYMLINK "${_cgpui_archive}")
    set(cgpui_FOUND FALSE)
    set(cgpui_NOT_FOUND_MESSAGE "Missing cgpui base archive: ${_cgpui_relative}")
    return()
  endif()
endforeach()
unset(_cgpui_archive)
unset(_cgpui_archives)
