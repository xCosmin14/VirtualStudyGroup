cmake_minimum_required(VERSION 3.16)

project(Client VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(QT_QML_GENERATE_QMLLS_INI ON)

find_package(Qt6 REQUIRED COMPONENTS Quick)

qt_standard_project_setup(REQUIRES 6.8)

# Content of downloaded design from Figma to Qt or similar
if (EXISTS "${CMAKE_CURRENT_LIST_DIR}/importedcontent/CMakeLists.txt")
    add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/importedcontent)
endif()

qt_add_executable(appClient
    main.cpp
)

set_source_files_properties(Theme.qml PROPERTIES
    QT_QML_SINGLETON_TYPE TRUE
)

qt_add_qml_module(appClient
    URI Client

    QML_FILES
        Theme.qml

        Main.qml
        components/auth/Login.qml components/auth/Register.qml
        components/Chats.qml
        components/Settings.qml
        components/NotificationsPopup.qml components/CircularAvatar.qml

    SOURCES
        sources/pagemgr/pagemgr.h sources/pagemgr/pagemgr.cpp

        sources/auth/login.h sources/auth/login.cpp
        sources/auth/register.h sources/auth/register.cpp
        sources/auth/auth_errors.h
        sources/settings/settings.cpp sources/settings/settings.h
        sources/search/search.cpp sources/search/search.h
        sources/state/appstate.cpp sources/state/appstate.h
        sources/networking/networking.cpp sources/networking/networking.h

    RESOURCES
        assets/icons/Notification.svg assets/icons/Search.svg assets/icons/Seen.svg
        assets/icons/AddFriend.svg assets/icons/RemoveFriend.svg assets/icons/AddButton.svg
        assets/images/FormBackground.jpg assets/images/FormLeftImg.png
        assets/images/Hamster1.jpg assets/images/Hamster2.jpg assets/images/Hamster3.jpg
        assets/images/LearningTogether.png
        assets/images/LoginIllustration.png
)

# Qt for iOS sets MACOSX_BUNDLE_GUI_IDENTIFIER automatically since Qt 6.1.
# If you are developing for iOS or macOS you should consider setting an
# explicit, fixed bundle identifier manually though.
set_target_properties(appClient PROPERTIES
#    MACOSX_BUNDLE_GUI_IDENTIFIER com.example.appClient
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

target_link_libraries(appClient
    PRIVATE Qt6::Quick
)

install(TARGETS appClient
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
