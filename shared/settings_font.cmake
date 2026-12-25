# Both players embed the prepared settings body face, SettingsFont.bin in this
# folder. G-Police also embeds its metallic titles from gp1/src with the same
# function. Each call writes ${CMAKE_CURRENT_BINARY_DIR}/settings/HEADER.
function(embed_settings_face face template header)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${face}")
    file(READ "${face}" bytes HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," settings_bytes "${bytes}")
    configure_file("${template}" "${CMAKE_CURRENT_BINARY_DIR}/settings/${header}" @ONLY)
endfunction()
embed_settings_face("${CMAKE_CURRENT_LIST_DIR}/SettingsFont.bin" "${CMAKE_CURRENT_LIST_DIR}/settings_font_data.h.in"
    settings_font_data.h)
