macro(plat_link_and_package)
    # libnativewindow only exists from API 26 (Android 8.0); nothing in the
    # engine needs it, so leave it out when targeting older devices (armv7/API 24).
    set(ANDROID_NATIVEWINDOW_LIB "")
    if(NOT ANDROID_PLATFORM_LEVEL OR ANDROID_PLATFORM_LEVEL GREATER_EQUAL 26)
        set(ANDROID_NATIVEWINDOW_LIB nativewindow)
    endif()

    target_link_libraries(sith_engine PRIVATE PNG::PNG ZLIB::ZLIB)
    target_link_libraries(sith_engine PRIVATE ${SDL2_COMMON_LIBS} GLESv1_CM GLESv2 GLESv3 log EGL ${GTK3_LIBRARIES} android jnigraphics ${ANDROID_NATIVEWINDOW_LIB} OpenSLES ${OPENAL_LIBRARY}) #GLEW::GLEW
     
    if(TARGET_USE_PHYSFS)
        target_link_libraries(sith_engine PRIVATE PhysFS::PhysFS_s)
        target_link_libraries(${BIN_NAME} PRIVATE PhysFS::PhysFS_s)
    endif()
    if(TARGET_USE_GAMENETWORKINGSOCKETS)
        target_link_libraries(sith_engine PRIVATE GameNetworkingSockets::GameNetworkingSockets)
    endif()

    target_link_libraries(sith_engine PRIVATE nlohmann_json::nlohmann_json)
    target_link_libraries(sith_engine PRIVATE dl) # dlopen, dlsym

    if(TARGET_USE_CURL)
        target_link_libraries(sith_engine PRIVATE curl)
    endif()
endmacro()