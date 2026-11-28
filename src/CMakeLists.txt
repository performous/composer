set(EXENAME ${CMAKE_PROJECT_NAME})
if(UNIX)
	# On UNIX, binary name is lowercase with no spaces
	string(TOLOWER ${EXENAME} EXENAME)
	string(REPLACE " " "-" EXENAME ${EXENAME})
endif()

find_package(Qt6 6.2 REQUIRED COMPONENTS Core Gui Widgets Xml Multimedia)
foreach(lib AVFormat AVCodec AVUtil SWResample)
	find_package(${lib} REQUIRED)
	message(STATUS "${lib} includes: ${${lib}_INCLUDE_DIRS}")
endforeach()

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

file(GLOB SOURCE_FILES CONFIGURE_DEPENDS "*.cc")
file(GLOB HEADER_FILES CONFIGURE_DEPENDS "*.hh" "libda/*.hpp")
file(GLOB UI_FILES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/ui/*.ui")
list(REMOVE_ITEM SOURCE_FILES "${CMAKE_CURRENT_SOURCE_DIR}/main.cc")

qt_wrap_ui(UI_SOURCES ${UI_FILES})

# Generate config.hh
configure_file(config.cmake.hh "${CMAKE_BINARY_DIR}/src/config.hh" @ONLY)

# Everything except main() goes to a static library so that the tests can link against it
add_library(composer_core STATIC ${SOURCE_FILES} ${HEADER_FILES} ${UI_SOURCES} "${CMAKE_SOURCE_DIR}/editor.qrc")
target_include_directories(composer_core PUBLIC ${CMAKE_BINARY_DIR}/src ${CMAKE_SOURCE_DIR}/src ${CMAKE_CURRENT_BINARY_DIR})
foreach(lib AVFormat AVCodec AVUtil SWResample)
	target_include_directories(composer_core SYSTEM PUBLIC ${${lib}_INCLUDE_DIRS})
	target_link_libraries(composer_core PUBLIC ${${lib}_LIBRARIES})
endforeach()
target_link_libraries(composer_core PUBLIC Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Xml Qt6::Multimedia)
target_compile_definitions(composer_core PUBLIC QT_DISABLE_DEPRECATED_UP_TO=0x050F00)
if(MSVC)
	target_compile_options(composer_core PUBLIC /W3 /utf-8)
else()
	target_compile_options(composer_core PRIVATE -Wall -Wno-sign-compare)
endif()

add_executable(${EXENAME} WIN32 main.cc)
target_link_libraries(${EXENAME} PRIVATE composer_core)


if(BUILD_TESTING)
	add_executable(test_songformats "${CMAKE_SOURCE_DIR}/tests/test_songformats.cc")
	target_link_libraries(test_songformats PRIVATE composer_core)
	add_test(NAME songformats COMMAND test_songformats "${CMAKE_SOURCE_DIR}/tests/data")
endif()

if(UNIX)
	install(TARGETS ${EXENAME} DESTINATION bin)
	install(FILES "../platform/composer.desktop" DESTINATION "share/applications/")
	install(FILES "../icons/composer.png" DESTINATION "share/pixmaps")
else()
	install(TARGETS ${EXENAME} DESTINATION .)
endif()
