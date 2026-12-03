cmake_minimum_required(VERSION 3.10)
project(KameraUygulamasi CXX C)  # C eklendi (SQLite için)

# C++17 standardını kullan
set(CMAKE_CXX_STANDARD 17)

# OpenCV'yi bul - vc16 binary'lerini kullan
set(OpenCV_DIR "C:/opencv/opencv/build/x64/vc16/lib")
find_package(OpenCV REQUIRED)

# SQLite kaynağı (C dosyası)
set(SQLITE_SRC libs/sqlite/sqlite3.c)

# Kaynak dosyaları
set(SOURCES
    main.cpp
    ROIManager.cpp
    PlateDetector.cpp
    HttpServer.cpp
    DatabaseManager.cpp
    VotingSystem.cpp # [YENI]
)

# Header dosyaları
set(HEADERS
    Common.h
    ROIManager.h
    PlateDetector.h
    HttpServer.h
    httplib.h
    DatabaseManager.h
    LogQueue.h # [YENI]
    VotingSystem.h # [YENI]
)

# Yürütülebilir dosyayı oluştur
add_executable(camera ${SOURCES} ${HEADERS} ${SQLITE_SRC})

# SQLite include path
target_include_directories(camera PRIVATE ${CMAKE_SOURCE_DIR})

# OpenCV ve HTTP server için gerekli kütüphaneleri bağla
target_link_libraries(camera ${OpenCV_LIBS} ws2_32)

# StreamFinder Executable
add_executable(stream_finder StreamFinder.cpp)
target_link_libraries(stream_finder ${OpenCV_LIBS})

