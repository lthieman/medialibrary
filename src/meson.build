medialib_src = [
  'Album.cpp',
  'Artist.cpp',
  'AudioTrack.cpp',
  'Device.cpp',
  'Factory.cpp',
  'File.cpp',
  'Chapter.cpp',
  'Folder.cpp',
  'Genre.cpp',
  'Composer.cpp',
  'Work.cpp',
  'Conductor.cpp',
  'Ensemble.cpp',
  'Label.cpp',
  'LockFile.cpp',
  'Media.cpp',
  'MediaLibrary.cpp',
  'Movie.cpp',
  'Playlist.cpp',
  'Settings.cpp',
  'Show.cpp',
  'Thumbnail.cpp',
  'ShowEpisode.cpp',
  'SubscriptionEpisode.cpp',
  'VideoTrack.cpp',
  'Metadata.cpp',
  'SubtitleTrack.cpp',
  'database/SqliteConnection.cpp',
  'database/SqliteTools.cpp',
  'database/SqliteTransaction.cpp',
  'database/SqliteErrors.cpp',
  'discoverer/DiscovererWorker.cpp',
  'discoverer/FsDiscoverer.cpp',
  'factory/DeviceListerFactory.cpp',
  'filesystem/common/CommonDevice.cpp',
  'filesystem/common/CommonDeviceLister.cpp',
  'filesystem/common/CommonFile.cpp',
  'filesystem/common/CommonDirectory.cpp',
  'filesystem/FsHolder.cpp',
  'logging/IostreamLogger.cpp',
  'logging/Logger.cpp',
  'metadata_services/MetadataParser.cpp',
  'metadata_services/LinkService.cpp',
  'thumbnails/ArtworkFetcher.cpp',
  'thumbnails/ThumbnailerWorker.cpp',
  'parser/Parser.cpp',
  'parser/ParserWorker.cpp',
  'parser/Task.cpp',
  'utils/Directory.cpp',
  'utils/Filename.cpp',
  'utils/ModificationsNotifier.cpp',
  'utils/Catalogue.cpp',
  'utils/WorkCategory.cpp',
  'utils/Strings.cpp',
  'utils/Url.cpp',
  'utils/File.cpp',
  'utils/TitleAnalyzer.cpp',
  'utils/Xml.cpp',
  'utils/SWMRLock.cpp',
  'utils/Date.cpp',
  'Bookmark.cpp',
  'Radio.cpp',
  'RadioCalendar.cpp',
  'RadioEngine.cpp',
  'MediaGroup.cpp',
  'utils/XxHasher.cpp',
  'utils/StringKey.cpp',
  'Deprecated.cpp',
  'Subscription.cpp',
  'CacheWorker.cpp',
  'Service.cpp',
]

use_xxhash_dispatch = host_machine.cpu_family() == 'x86' or host_machine.cpu_family() == 'x86_64'

if use_xxhash_dispatch
  add_project_arguments('-DXXHASH_DYNAMIC_DISPATCH=1', language: ['cpp'])
  if libxxhash_dep.found() and \
     not cxx.has_header('xxh_x86dispatch.h', dependencies: libxxhash_dep)
      message('System provided libxxhash doesn\'t provide a dispatcher, using our version')
      libxxhash_dep = disabler()
  endif
endif

if not libxxhash_dep.found()
  xxhash_lib = []
  if use_xxhash_dispatch
    xxhash_lib = static_library('xxhash',
      ['utils/xxhash/xxh_x86dispatch.c']
    )
  endif
  xxhash_inc = include_directories('utils/xxhash')
  libxxhash_dep = declare_dependency(link_with: xxhash_lib,
    include_directories: [xxhash_inc]
  )
endif

if libvlcpp_dep.found()
  medialib_src += [
    'thumbnails/CoreThumbnailer.cpp',
    'thumbnails/CoreThumbnailer.h',
  ]
  medialib_src += [
    'metadata_services/vlc/VLCMetadataService.cpp',
    'metadata_services/vlc/Common.cpp',
    'utils/VLCInstance.cpp',
    'filesystem/libvlc/FileSystemFactory.cpp',
    'filesystem/libvlc/Directory.cpp',
    'filesystem/libvlc/File.cpp',
    'filesystem/libvlc/Device.cpp',
    'filesystem/libvlc/DeviceLister.cpp',
    'LibvlcCacher.cpp',
  ]
endif

if host_machine.system() == 'linux'
    medialib_src += 'filesystem/unix/DeviceLister.cpp'
elif host_machine.system() == 'darwin'
        medialib_src += 'filesystem/darwin/DeviceLister.mm'
        medialib_src += 'filesystem/darwin/DisplayName.mm'
elif host_machine.system() == 'windows'
        medialib_src += 'filesystem/win32/DeviceLister.cpp'
endif

if host_machine.system() == 'windows'
    # DLL version suffix is a single number on Windows, skip it until a stable 1.0.
    medialib_soversion = ''
else
    # Minor releases may break ABI.
    medialib_soversion = project_ver_arr[0] + '.' + project_ver_arr[1]
endif

if host_machine.system() == 'windows'
  mpr_dep = cxx.find_library('mpr', required: true)
else
  mpr_dep = []
endif

# Let the library find its sibling dependencies (e.g. a bundled libutf8proc)
# when the whole tree is installed in a private, possibly relocated, prefix.
medialib_rpath = host_machine.system() == 'linux' ? '$ORIGIN' : ''

medialib = library('medialibrary', medialib_src,
    dependencies: [
        sqlite3_dep,
        libvlcpp_dep,
        threads_dep,
        libxxhash_dep,
        libutf8proc_dep,
        macosx_dep,
        mpr_dep,
    ],
    install: true,
    install_rpath: medialib_rpath,
    soversion: medialib_soversion,
    version: meson.project_version(),
    include_directories: includes
)
