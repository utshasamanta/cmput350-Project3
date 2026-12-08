add_executable(${PROJECT_NAME} main.cpp GameScenes.cpp)

target_include_directories(${PROJECT_NAME} PUBLIC ${CMAKE_SOURCE_DIR}/engine)
target_compile_features(${PROJECT_NAME} PRIVATE cxx_std_20)
target_link_libraries(${PROJECT_NAME} PRIVATE ECS)
enable_warnings(${PROJECT_NAME})

add_executable(GameTest GameTest.cpp)
target_include_directories(GameTest PRIVATE ${CMAKE_SOURCE_DIR}/engine)
target_compile_features(GameTest PRIVATE cxx_std_20)
target_link_libraries(GameTest PRIVATE ECS)
enable_warnings(GameTest)
