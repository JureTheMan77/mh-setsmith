# what both programs need: the database file, the SQLite wrapper and the string helpers

add_library(mhfu_common STATIC
        database_location.cpp
        database_location.h
        sqlite_error.cpp
        sqlite_error.h
        sqlite_database.cpp
        sqlite_database.h
        sqlite_statement.cpp
        sqlite_statement.h
        string_tools.cpp
        string_tools.h
)
target_link_libraries(mhfu_common PRIVATE SQLite3::SQLite3)
target_compile_features(mhfu_common PUBLIC cxx_std_26)

# the include path is the repository root, so the headers are included as common/<name>.h
target_include_directories(mhfu_common PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_compile_options(mhfu_common PRIVATE -Wall -Wextra)
