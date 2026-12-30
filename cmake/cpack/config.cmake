set(CPACK_ASSET_DIR "${PROJECT_SOURCE_DIR}/cmake/cpack/assets")
set(XIA_BRANDING_LOGO "${CPACK_ASSET_DIR}/xia_logo_blue_no_text.ico")

# General Configuration
set(CPACK_PACKAGE_CONTACT "support@xia.com")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://xia.com")
set(CPACK_PACKAGE_VENDOR "XIA LLC")
if (CMAKE_BUILD_TYPE MATCHES "Debug")
    set(CPACK_PACKAGE_VERSION "${XDAQS_SEMVER}-debug")
else ()
    set(CPACK_PACKAGE_VERSION "${XDAQS_SEMVER}")
endif ()
set(CPACK_PACKAGE_VERSION_MAJOR ${PROJECT_VERSION_MAJOR})
set(CPACK_PACKAGE_VERSION_MINOR ${PROJECT_VERSION_MINOR})
set(CPACK_PACKAGE_VERSION_PATCH "${PROJECT_VERSION_PATCH}")
set(CPACK_RESOURCE_FILE_LICENSE "${PROJECT_SOURCE_DIR}/LICENSE.txt")

set(CPACK_PACKAGE_INSTALL_DIRECTORY "xia/${PROJECT_NAME}/${XDAQS_SEMVER}")

# Source Configuration
set(CPACK_SOURCE_GENERATOR "ZIP")
set(CPACK_SOURCE_IGNORE_FILES
    "\\\\.git/"
    "cmake/cpack"
    "build.*/"
    "dev/"
    "platform/"
    "scripts/"
    "\\\\.*~$"
    "\\\\.pxp$"
    )

if (WIN32)
    set(CPACK_PACKAGE_INSTALL_DIRECTORY "xia\\\\${PROJECT_NAME}\\\\${XDAQS_SEMVER}")

    set(CPACK_GENERATOR "NSIS;ZIP")

    set(CPACK_NSIS_BRANDING_TEXT " ")
    set(CPACK_NSIS_CONTACT "support@xia.com")

    set(MSG_TEXT "The ${PROJECT_NAME} setup has detected that ")
    string(APPEND MSG_TEXT "the following critical component is ")
    string(APPEND MSG_TEXT "missing:$\\\\nOpenSSL (64-bit Full Version)")
    string(APPEND MSG_TEXT "$\\\\n$\\\\n${PROJECT_NAME} will not ")
    string(APPEND MSG_TEXT "function properly without this component.")
    string(APPEND MSG_TEXT "$\\\\nDownload OpenSSL now?")

    set(CPACK_NSIS_DEFINES "")
    string(APPEND CPACK_NSIS_DEFINES
           "!define MUI_STARTMENUPAGE_DEFAULTFOLDER \\\"${CPACK_PACKAGE_VENDOR}\\\\${PROJECT_NAME}\\\"\n"
           "\n"
           "; Tell NSIS to run CheckOpenSSL before rendering the first page (Welcome)\n"
           "!define MUI_PAGE_CUSTOMFUNCTION_PRE CheckOpenSSL\n"
           "\n"
           "Function CheckOpenSSL\n"
           "    Push $0\n"
           "\n"
           "    ; 1. Check if it is in the system PATH\n"
           "    SearchPath $0 \\\"openssl.exe\\\"\n"
           "    StrCmp $0 \\\"\\\" \\\"\\\" openssl_found\n"
           "\n"
           "    ; 2. Fallback to common default 64-bit installation paths using native backslashes\n"
           "    IfFileExists \\\"$PROGRAMFILES64\\\\OpenSSL-Win64\\\\bin\\\\openssl.exe\\\" openssl_found\n"
           "    IfFileExists \\\"C:\\\\Program Files\\\\OpenSSL-Win64\\\\bin\\\\openssl.exe\\\" openssl_found\n"
           "    IfFileExists \\\"C:\\\\OpenSSL-Win64\\\\bin\\\\openssl.exe\\\" openssl_found\n"
           "\n"
           "    ; 3. If completely missing, show the warning\n"
           "    MessageBox MB_YESNOCANCEL|MB_ICONEXCLAMATION "
           "\\\"${MSG_TEXT}\\\" "
           "IDYES open_url IDNO openssl_found\n"
           "\n"
           "    ; If Cancel is clicked, exit the installer entirely\n"
           "    Quit\n"
           "\n"
           "open_url:\n"
           "    ExecShell \\\"open\\\" "
           "\\\"https://slproweb.com/products/Win32OpenSSL.html\\\"\n"
           "    Quit\n"
           "\n"
           "openssl_found:\n"
           "    Pop $0\n"
           "FunctionEnd\n"
           )

    set(CPACK_NSIS_DISPLAY_NAME ${PROJECT_NAME})
    set(CPACK_NSIS_ENABLE_UNINSTALL_BEFORE_INSTALL ON)
    set(CPACK_NSIS_HELP_LINK "https://xia.com")
    set(CPACK_NSIS_INSTALLED_ICON_NAME ${XIA_BRANDING_LOGO})
    set(CPACK_NSIS_MODIFY_PATH ON)
    set(CPACK_NSIS_MUI_HEADERIMAGE "${CPACK_ASSET_DIR}/mui_headerimage.bmp")
    set(CPACK_NSIS_MUI_ICON ${XIA_BRANDING_LOGO})
    set(CPACK_NSIS_MUI_UNIICON ${XIA_BRANDING_LOGO})
    set(CPACK_PACKAGE_INSTALL_REGISTRY_KEY "XIA ${PROJECT_NAME} ${PROJECT_VERSION}")

    if (CMAKE_BUILD_TYPE MATCHES "Debug")
        set(CMAKE_INSTALL_UCRT_LIBRARIES TRUE)
        set(CMAKE_INSTALL_DEBUG_LIBRARIES TRUE)
        set(CMAKE_INSTALL_DEBUG_LIBRARIES_ONLY TRUE)
    endif ()
    include(InstallRequiredSystemLibraries)

    if (XDAQS_SIGN)
        find_package(signtool)
        if (signtool_EXECUTABLE)
            set(CPACK_NSIS_EXTRA_INSTALL_COMMANDS "!finalize '\\\"${signtool_EXECUTABLE}\\\" sign /fd SHA256 /td SHA256 /a /tr \\\"http://timestamp.entrust.net/rfc3161ts2\\\" %1'")
            set(CPACK_NSIS_EXTRA_UNINSTALL_COMMANDS "!uninstfinalize '\\\"${signtool_EXECUTABLE}\\\" sign /fd SHA256 /td SHA256 /a /tr \\\"http://timestamp.entrust.net/rfc3161ts2\\\" %1'")
        endif ()
    endif ()

elseif (CMAKE_SYSTEM_NAME MATCHES "FreeBSD")
    set(CPACK_GENERATOR "TGZ")
else ()
    # Linux / Debian
    set(CPACK_GENERATOR "DEB;TGZ")
    set(CPACK_DEBIAN_PACKAGE_MAINTAINER "XIA LLC <support@xia.com>")
    # Automatically resolve shared library dependencies (libyaml-cpp, libssl, libc, etc.)
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
endif ()

set(CPACK_TARGET_DEPENDS ${PROJECT_NAME} omnitool ${PROJECT_NAME}_sdk)

if (WIN32)
    add_custom_target(generate_exe
                      COMMAND ${CMAKE_CPACK_COMMAND} -G NSIS -C $<CONFIG>
                      DEPENDS ${CPACK_TARGET_DEPENDS}
                      WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
                      COMMENT "Generating NSIS Executable..."
                      )
    add_custom_target(generate_zip
                      COMMAND ${CMAKE_CPACK_COMMAND} -G ZIP -C $<CONFIG>
                      DEPENDS ${CPACK_TARGET_DEPENDS}
                      WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
                      COMMENT "Generating ZIP Archive..."
                      )
else ()
    add_custom_target(generate_tgz
                      COMMAND ${CMAKE_CPACK_COMMAND} -G TGZ -C $<CONFIG>
                      DEPENDS ${CPACK_TARGET_DEPENDS}
                      WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
                      COMMENT "Generating TGZ Archive..."
                      )

    if (CMAKE_SYSTEM_NAME MATCHES "Linux")
        add_custom_target(generate_deb
                          COMMAND ${CMAKE_CPACK_COMMAND} -G DEB -C $<CONFIG>
                          DEPENDS ${CPACK_TARGET_DEPENDS}
                          WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
                          COMMENT "Generating DEB Package..."
                          )
    endif ()
endif ()

set(ZIP_NAME "${PROJECT_NAME}-${XDAQS_SEMVER}-src.zip")
configure_file("${PROJECT_SOURCE_DIR}/cmake/cpack/package_source.cmake.in"
               "${CMAKE_BINARY_DIR}/package_source.cmake" @ONLY)
add_custom_target(generate_src
                  COMMAND ${CMAKE_COMMAND} -P "${CMAKE_BINARY_DIR}/package_source.cmake"
                  WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
                  COMMENT "Generating exact-whitelist Source Archive..."
                  )

# -------------------------------------------------------------------------
# NSIS Template Override
# Dynamically patches the system default template
# -------------------------------------------------------------------------

# 1. Locate the system's default CPack NSIS template
set(SYSTEM_NSIS_TEMPLATE "${CMAKE_ROOT}/Modules/Internal/CPack/NSIS.template.in")
if (NOT EXISTS "${SYSTEM_NSIS_TEMPLATE}")
    set(SYSTEM_NSIS_TEMPLATE "${CMAKE_ROOT}/Modules/NSIS.template.in")
endif ()

file(READ "${SYSTEM_NSIS_TEMPLATE}" NSIS_TEMPLATE_CONTENT)

# 2. Disable the Start Menu UI Page
string(REGEX REPLACE "!insertmacro[ \t]+MUI_PAGE_STARTMENU[ \t]+Application[ \t]+\\$STARTMENU_FOLDER"
       "; (Start Menu Page Disabled)"
       NSIS_TEMPLATE_CONTENT "${NSIS_TEMPLATE_CONTENT}")

# 3. Disable Start Menu Shortcut Creation & Cleanup
string(REGEX REPLACE "!insertmacro[ \t]+MUI_STARTMENU_WRITE_BEGIN[ \t]+Application"
       "!if 0 ; (Start Menu Shortcuts Disabled)"
       NSIS_TEMPLATE_CONTENT "${NSIS_TEMPLATE_CONTENT}")
string(REGEX REPLACE "!insertmacro[ \t]+MUI_STARTMENU_WRITE_END"
       "!endif"
       NSIS_TEMPLATE_CONTENT "${NSIS_TEMPLATE_CONTENT}")

# 4. Hide the Desktop Checkbox at Runtime (Directly after extraction)
string(REPLACE "!insertmacro MUI_INSTALLOPTIONS_EXTRACT \"NSIS.InstallOptions.ini\""
       "!insertmacro MUI_INSTALLOPTIONS_EXTRACT \"NSIS.InstallOptions.ini\"\n  WriteINIStr \"$PLUGINSDIR\\\\NSIS.InstallOptions.ini\" \"Field 5\" \"Type\" \"Label\"\n  WriteINIStr \"$PLUGINSDIR\\\\NSIS.InstallOptions.ini\" \"Field 5\" \"Text\" \"\""
       NSIS_TEMPLATE_CONTENT "${NSIS_TEMPLATE_CONTENT}")

# 5. Force the internal desktop shortcut variable to 0
string(REGEX REPLACE "!insertmacro[ \t]+MUI_INSTALLOPTIONS_READ[ \t]+\\$INSTALL_DESKTOP[ \t]+\"NSIS.InstallOptions.ini\"[ \t]+\"Field 5\"[ \t]+\"State\""
       "StrCpy $INSTALL_DESKTOP \"0\""
       NSIS_TEMPLATE_CONTENT "${NSIS_TEMPLATE_CONTENT}")

# 6. Write out the patched template
set(CUSTOM_CPACK_DIR "${CMAKE_BINARY_DIR}/cpack_custom")
file(MAKE_DIRECTORY "${CUSTOM_CPACK_DIR}")
file(WRITE "${CUSTOM_CPACK_DIR}/NSIS.template.in" "${NSIS_TEMPLATE_CONTENT}")

# 7. Force CPack to use this custom module path
set(CPACK_MODULE_PATH "${CUSTOM_CPACK_DIR}" CACHE PATH "Custom CPack Modules" FORCE)

include(CPack)