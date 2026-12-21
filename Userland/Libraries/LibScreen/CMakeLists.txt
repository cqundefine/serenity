set(SOURCES
    ScreenLayout.cpp
)

serenity_lib(LibScreen screen)
target_link_libraries(LibScreen PRIVATE LibCore LibIPC)
