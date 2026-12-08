# ---------------------------------------------------------------- core library (no UI)
add_library(directorcore STATIC
    core/jsonio.cpp core/jsonio.h
    core/slug.cpp core/slug.h
    core/project.cpp core/project.h
    core/cutlist.cpp core/cutlist.h
    prompt/templateengine.cpp prompt/templateengine.h
    prompt/templatestore.cpp prompt/templatestore.h
    prompt/mentionresolver.cpp prompt/mentionresolver.h
    prompt/promptcomposer.cpp prompt/promptcomposer.h
    providers/modelinfo.cpp providers/modelinfo.h
    providers/net.cpp providers/net.h
    providers/provider.cpp providers/provider.h
    providers/mockprovider.cpp providers/mockprovider.h
    providers/openrouterprovider.cpp providers/openrouterprovider.h
    providers/googleprovider.cpp providers/googleprovider.h
    providers/xaiprovider.cpp providers/xaiprovider.h
    providers/elevenlabsprovider.cpp providers/elevenlabsprovider.h
    providers/runwayprovider.cpp providers/runwayprovider.h
    providers/runwareprovider.cpp providers/runwareprovider.h
    providers/mcpprovider.cpp providers/mcpprovider.h
    mcp/mcpclient.cpp mcp/mcpclient.h
    mcp/mcpauth.cpp mcp/mcpauth.h
    providers/openaicompatprovider.cpp providers/openaicompatprovider.h
    providers/providerregistry.cpp providers/providerregistry.h
    jobs/job.cpp jobs/job.h
    jobs/jobqueue.cpp jobs/jobqueue.h
    media/graybox.cpp media/graybox.h
    media/mediaservice.cpp media/mediaservice.h
    secrets/secretstore.cpp secrets/secretstore.h
    chat/chatsession.cpp chat/chatsession.h
    app/director.cpp app/director.h
    app/scrollspeed.cpp app/scrollspeed.h
)
target_include_directories(directorcore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(directorcore PUBLIC Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::Multimedia)
target_compile_definitions(directorcore PUBLIC
    DIRECTOR_VERSION="${PROJECT_VERSION}")
if(DIRECTOR_KEYCHAIN_TARGET)
    target_link_libraries(directorcore PUBLIC ${DIRECTOR_KEYCHAIN_TARGET})
    target_compile_definitions(directorcore PUBLIC DIRECTOR_HAVE_KEYCHAIN)
    if(DIRECTOR_KEYCHAIN_INCLUDE)
        target_include_directories(directorcore PUBLIC ${DIRECTOR_KEYCHAIN_INCLUDE})
    endif()
endif()

file(GLOB DIRECTOR_TEMPLATES ${PROJECT_SOURCE_DIR}/resources/templates/*.tmpl)
qt_add_resources(directorcore "director_templates"
    PREFIX "/"
    BASE ${PROJECT_SOURCE_DIR}/resources
    FILES ${DIRECTOR_TEMPLATES})

