executable('sqlite_load', 'SqliteLoadTest.cpp',
    link_with: [medialib],
    include_directories: [includes, test_include_dir],
    dependencies: [sqlite3_dep, threads_dep],
    build_by_default: true
)
