project('medialibrary', ['cpp','c'],
  license: 'LGPLv2+',
  version: '0.15.0',
  meson_version: '>=0.63',
  default_options: [
    'cpp_std=c++14',
    'buildtype=debug',
    'warning_level=3',
    'b_ndebug=if-release'
  ]
)

macosx_dep = []
if host_machine.system() == 'darwin'
  add_languages('objcpp', required: true)
  # https://github.com/mesonbuild/meson/issues/5495
  add_global_arguments('-std=c++14', language: 'objcpp')
  macosx_dep = dependency('appleframeworks', modules: 'foundation')
endif

cdata = configuration_data()

project_ver_arr = meson.project_version().split('.')
cdata.set('PROJECT_VERSION_MAJOR', project_ver_arr[0])
cdata.set('PROJECT_VERSION_MINOR', project_ver_arr[1])
cdata.set('PROJECT_VERSION_MICRO', project_ver_arr[2])

cxx = meson.get_compiler('cpp')

if get_option('b_sanitize') == 'thread'
  if cxx.get_id() != 'clang'
    error('thread sanitizer requires clang and libc++')
  endif
  add_project_arguments('-stdlib=libc++', language: 'cpp')
  add_project_link_arguments('-stdlib=libc++', language: 'cpp')
endif


cdata.set('PROJECT_VERSION', meson.project_version())
cdata.set('_FILE_OFFSET_BITS', 64)

if host_machine.system() == 'windows'
  cdata.set('_WIN32_WINNT', '0x601')
  cdata.set('_UNICODE', 1)
  cdata.set('UNICODE', 1)
  cdata.set('_POSIX_C_SOURCE', '200809L')
  cdata.set('_BSD_SOURCE', 1)
  cdata.set('_GNU_SOURCE', 1)
endif

if cxx.has_function('link')
  cdata.set('HAVE_LINK', 1)
endif

message('Checking for C++11 thread support')
if cxx.compiles('''#include <thread>
    struct ThreadRunner
    {
        void run();
    };
    int main() {
        std::thread t;
        ThreadRunner tr;
        std::thread t2{ &ThreadRunner::run, tr };
    }''')
  cdata.set('CXX11_THREADS', 1)
endif

message('Checking for C++11 mutex support')
if cxx.compiles('''#include <mutex>
    int main() { std::mutex m; }''')
  cdata.set('CXX11_MUTEX', 1)
endif

message('Checking for C++11 thread_local support')
if cxx.compiles('thread_local int seaOtter = 0; int main() {}')
  cdata.set('CXX11_THREAD_LOCAL', 1)
endif

message('Checking for C++11 condition_variable support')
if cxx.compiles('''#include <condition_variable>
    int main() { std::condition_variable cv; }''')
  cdata.set('CXX11_CONDITION_VARIABLE', 1)
endif

if host_machine.system() == 'windows'
    threads_dep = []
else
  pthreads = dependency('threads', required: true)
  if get_option('libtool_workaround')
    libtool_forced_ldflags = ['-lpthread']
    if cxx.find_library('atomic', required: false).found()
      libtool_forced_ldflags += '-latomic'
    endif
    threads_dep = declare_dependency(link_args: libtool_forced_ldflags, dependencies: pthreads)
  else
    threads_dep = pthreads
  endif
endif

sqlite3_dep = dependency('sqlite3', version: '>= 3.33.0',
                         required: true,
                         fallback: ['sqlite3', 'sqlite3_dep'])

# We can't run without FTS3 and it's presence can only be asserted via a
# runtime check.
if sqlite3_dep.type_name() == 'internal'
  message('Skipping FTS3 check')
elif meson.can_run_host_binaries()
  fts3_check = cxx.run('''#include <sqlite3.h>
    int main(void) { return sqlite3_compileoption_used("ENABLE_FTS3") ? 0 : 1; }''',
    dependencies: sqlite3_dep, name: 'FTS3 support')
  if not fts3_check.compiled() or fts3_check.returncode() != 0
    error('sqlite3 is not built with FTS3 support')
  endif
  unicode61_check = cxx.run('''#include <sqlite3.h>
    int main(void) {
      sqlite3* db;
      if (sqlite3_open(":memory:", &db) != SQLITE_OK)
        return 1;
      int res = sqlite3_exec(db, "CREATE VIRTUAL TABLE t USING "
          "FTS3(tokenize=unicode61 \"remove_diacritics=2\")", nullptr, nullptr, nullptr);
      sqlite3_close(db);
      return res == SQLITE_OK ? 0 : 1;
    }''',
    dependencies: sqlite3_dep, name: 'FTS3 unicode61 tokenizer')
  if not unicode61_check.compiled() or unicode61_check.returncode() != 0
    error('sqlite3 is not built with the FTS3 unicode61 tokenizer')
  endif
else
  warning('Cannot check for sqlite3 FTS3 support when cross-compiling without an exe_wrapper')
endif

libvlc_dep = []
libvlcpp_dep = dependency('libvlcpp', required: get_option('libvlc'))
if libvlcpp_dep.found()
  libvlc_dep = dependency('libvlc', version: '>= 4.0')
  cdata.set('HAVE_LIBVLC', 1)
endif

libxxhash_dep = dependency('libxxhash', required: false)
libutf8proc_dep = dependency('libutf8proc', version: '>= 2.3.0',
                             fallback: ['utf8proc', 'utf8proc_dep'])
if host_machine.system() == 'windows'
  # utf8proc is linked statically there; without this its header declares the
  # functions dllimport and the link fails with undefined __imp_utf8proc_*
  add_project_arguments('-DUTF8PROC_STATIC', language: ['c', 'cpp'])
endif

if get_option('fuzz')
  if not cxx.has_argument('-fsanitize=fuzzer-no-link')
    error('Selected compiler doesn\'t support libfuzzer')
  endif
  add_project_arguments('-fsanitize=fuzzer-no-link,address,undefined', language: 'cpp')
endif

config_h = configure_file(input: 'config.h.in', output: 'config.h', configuration: cdata)
add_project_arguments('-DHAVE_CONFIG_H=1', language: ['cpp'])

includes = include_directories('.', 'include', 'src')
subdir('include')
subdir('src')

# Ideally we shouldn't need an option to build tests, but we need
# https://github.com/mesonbuild/meson/issues/2518
# to be fixed first
if libvlcpp_dep.found() and not get_option('tests').disabled()
  subdir('test')
endif

benchmark_dep = dependency('benchmark', required: false, static: true)
if benchmark_dep.found() and get_option('b_sanitize') != 'thread'
  subdir('benchmark')
endif

pkg = import('pkgconfig')
pkg.generate(libraries: medialib,
  version: meson.project_version(),
  name: 'medialibrary',
  description: 'cross platform medialibrary'
)
