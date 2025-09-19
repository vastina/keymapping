cmake_minimum_required(VERSION 3.16)

project(KEYMAPPING LANGUAGES CXX)

if(WIN32)
  set(env "C:/Users/71958/AppData/Local/.xmake/packages") # packages location
  include_directories(
    "D:\\Microsoft Visual Studio\\2022\\Community\\VC\\Tools\\MSVC\\14.38.33130\\include"
  ) # clangd cat't find it automatically
  set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /O2")
  set(CMAKE_CXX_FLAGS_DEBUG
      "${CMAKE_CXX_FLAGS_DEBUG} /Od /W3 -fsanitize=address /Zi")
elseif(LINUX)
  set(CMAKE_CXX_STANDARD 20)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
  set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -O2")
  set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -Og")
endif()
cmake_policy(SET CMP0074 NEW) # for xxx_root
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)


if(WIN32)
  set(Qt6_ROOT "D:\\Qt\\6.7.2\\msvc2019_64")
elseif(LINUX)
  set(CMAKE_AUTOUIC ON)
  set(CMAKE_AUTOMOC ON)
  set(CMAKE_AUTORCC ON)
endif()

find_package(
  Qt6 REQUIRED
  COMPONENTS Core
             Gui
             Widgets
)

set(SOURCE_DIR "${CMAKE_SOURCE_DIR}/src")
function(SetupProject dir_name)

  file(GLOB SOURCES_${dir_name} "${SOURCE_DIR}/${dir_name}/*.cpp")
  if(WIN32)
    set(_outname "${dir_name}")
  elseif(LINUX)
    set(_outname "${dir_name}.out")
  endif()

  add_executable(${_outname} ${SOURCES_${dir_name}})
  if(WIN32)
    set_property(TARGET ${_outname} PROPERTY CXX_STANDARD 20
                                             CXX_STANDARD_REQUIRED YES)
    set_target_properties(${_outname} PROPERTIES COMPILE_FLAGS
                                                 "${COMPILE_FLAGS} /utf-8")
    # set_target_properties(
    #   ${_outname}
    #   PROPERTIES WIN32_EXECUTABLE TRUE
    #              LINK_FLAGS
    #              "${LINK_FLAGS} /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup")
  endif()

  
endfunction()

function(TargetQt6 dir_name)
  if(WIN32)
    set(_outname "${dir_name}")
  elseif(LINUX)
    set(_outname "${dir_name}.out")
  endif()
  target_link_libraries(
    ${_outname}
    PRIVATE Qt6::Core
            Qt6::Gui
            Qt6::Widgets
  )
endfunction(TargetQt6 dir_name)

SetupProject(keymapping)
TargetQt6(keymapping)

if(WIN32)
  SetupProject(test)
endif()

set(EXECUTABLE_OUTPUT_PATH ${CMAKE_SOURCE_DIR}/bin)
