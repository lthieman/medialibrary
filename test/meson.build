test_include_dir = include_directories('.')

if get_option('fuzz')
  subdir('fuzz')
else
  subdir('unittest')

  json_dep = dependency('nlohmann_json', required: true)
  subdir('samples')

  subdir('discoverer')
  subdir('sqlite_load')
  subdir('fast_teardown')
  subdir('fast_discover_cancel')
  subdir('subscriptions_importer')
endif
