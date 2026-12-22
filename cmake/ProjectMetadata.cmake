function(setupProjectMetadata)

    set(PROJECT_NAME "QMLHttpRequest")
    set(PROJECT_VERSION_MAJOR 1)
    set(PROJECT_VERSION_MINOR 1)
    set(PROJECT_VERSION_PATCH 0)
    set(PROJECT_VERSION_TWEAK 0)
    set(PROJECT_VERSION "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}.${PROJECT_VERSION_PATCH}")
    if(NOT PROJECT_VERSION_TWEAK EQUAL 0)
        string(APPEND PROJECT_VERSION ".${PROJECT_VERSION_TWEAK}")
    endif()
    set(PROJECT_VERSION_TYPE "alpha")
    set(PROJECT_LICENSE_TYPE "MIT")
    set(PROJECT_CREATOR "Alireza")
    set(PROJECT_LANGUAGES "CXX")
    set(PROJECT_DESCRIPTION "A XmlHttpRequest like module for QML providing more HTTP functionality like timeout, upload and download files, etc")
    set(PROJECT_HOMEPAGE_URL "https://github.com/AlirezaHs95/QmlHttpRequest")

    return(PROPAGATE
        PROJECT_NAME
        PROJECT_VERSION_MAJOR
        PROJECT_VERSION_MINOR
        PROJECT_VERSION_PATCH
        PROJECT_VERSION_TWEAK
        PROJECT_VERSION
        PROJECT_VERSION_TYPE
        PROJECT_LICENSE_TYPE
        PROJECT_CREATOR
        PROJECT_LANGUAGES
        PROJECT_DESCRIPTION
        PROJECT_HOMEPAGE_URL
    )

endfunction()
