if(USE_SYSTEM_ZLIB)
    list(REMOVE_ITEM CMAKE_MODULE_PATH ${CMAKE_CURRENT_LIST_DIR})
    find_package(ZLIB)
    list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_LIST_DIR})
else()
    if(NOT TARGET ZLIB::ZLIB)
        add_library(ZLIB::ZLIB INTERFACE IMPORTED GLOBAL)
        if(MSVC)
            # Let CMake track the bundled target and its per-configuration
            # output instead of hard-coding a legacy MSVC library filename.
            set_target_properties(ZLIB::ZLIB PROPERTIES
                INTERFACE_LINK_LIBRARIES zlibstatic)
        elseif(WIN32)
            # MinGW: zlib adds an "s" suffix to the static library on Windows → libzs.a
            set_target_properties(ZLIB::ZLIB PROPERTIES
                IMPORTED_LOCATION "${CMAKE_BINARY_DIR}/3rdparty/zlib/zlib/libzs.a")
        else()
            # On non-MSVC, zlib OUTPUT_NAME is "z" → libz.a
            set_target_properties(ZLIB::ZLIB PROPERTIES
                IMPORTED_LOCATION "${CMAKE_BINARY_DIR}/3rdparty/zlib/zlib/libz.a")
        endif()
        set_target_properties(ZLIB::ZLIB PROPERTIES
            INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_SOURCE_DIR}/3rdparty/zlib/zlib;${CMAKE_BINARY_DIR}/3rdparty/zlib/zlib")
    endif()
    set(ZLIB_FOUND TRUE)
endif()
