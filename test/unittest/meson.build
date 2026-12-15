# Declare 2 convenience libraries with common code, but do not link directly
# with it, otherwise meson would propagate the sqlite dependency when linking
# with it, while medialibrary already linked with sqlite, causing multiple
# definition of sqlite symbols

common_test_code = static_library('common_test_code',
  [
    'MediaLibraryTester.cpp',
    'mocks/FileSystem.cpp',
    'mocks/filesystem/MockDevice.cpp',
    'mocks/filesystem/MockDirectory.cpp',
    'mocks/filesystem/MockFile.cpp',
  ],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
)

common_test_objs = common_test_code.extract_all_objects(recursive: false)

album_test_exe = executable('album_tests', 'AlbumTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

album_tests = [
  'Create',
  'Fetch',
  'AddTrack',
  'RemoveTrack',
  'NbTrack',
  'TracksByGenre',
  'SetReleaseDate',
  'SetShortSummary',
  'GetThumbnail',
  'FetchAlbumFromTrack',
  'Artists',
  'AlbumArtist',
  'SortAlbumThenArtist',
  'SearchByTitle',
  'SearchByArtist',
  'SearchNoDuplicate',
  'SearchNoUnknownAlbum',
  'SearchAfterDeletion',
  'SearchAfterArtistUpdate',
  'AutoDelete',
  'SortTracks',
  'Sort',
  'SortByPlayCount',
  'SortByArtist',
  'SortByNonSensical',
  'Duration',
  'SearchAndSort',
  'SearchTracks',
  'NbDiscs',
  'CheckDbModel',
  'SortByDuration',
  'SortByInsertionDate',
  'ConvertToExternal',
  'Public',
  'Favorite',
]
foreach t : album_tests
  test('Album.' + t, album_test_exe, args: t, suite: ['unittest', 'Album'])
endforeach

device_fs_test_exe = executable('device_fs_tests', 'DeviceFsTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep, threads_dep],
  build_by_default: false,
)

device_fs_tests = [
  'RemoveDisk',
  'UnmountDisk',
  'ReplugDisk',
  'ReplugDiskWithExtraFiles',
  'RemoveAlbumAndArtist',
  'RemoveArtist',
  'PartialAlbumRemoval',
  'ChangeDevice',
  'UnknownMountpoint',
  'OutdatedDevices',
  'RemovableMountPointName',
  'RemoveShowEpisodes',
  'PartialRemoveShowEpisodes',
  'MediaGroupPresence',
  'GenrePresence',
  'PlaylistPresence',
  'FolderPresence',
  'CompareMountpoints',
  'RelativeMrl',
  'RemoveMissingAlbumTrack',
]

foreach t : device_fs_tests
  test('DeviceFs.' + t, device_fs_test_exe, args: t, suite: ['unittest', 'DeviceFs'])
endforeach

device_test_exe = executable('device_tests', 'DeviceTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

device_tests = [
  'Create',
  'SetPresent',
  'CheckDbModel',
  'MultipleScheme',
  'IsKnown',
  'DeleteRemovable',
  'Mountpoints',
  'FetchCachedMountpoint',
  'UpdateLastSeen',
]

foreach t : device_tests
  test('Device.' + t, device_test_exe, args: t, suite: ['unittest', 'Device'])
endforeach

album_track_tests = [
  'Create',
  'GetAlbum',
]

album_track_test_exe = executable('album_track_tests', 'AlbumTrackTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

foreach t : album_track_tests
  test('AlbumTrack.' + t, album_track_test_exe, args: t, suite: ['unittest', 'AlbumTrack'])
endforeach

misc_test_exe = executable('misc_tests', 'MiscTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  cpp_args: '-DSRC_DIR="' + meson.project_source_root() + '"',
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

misc_tests = [
  'MediaExtensions',
  'PlaylistExtensions',
  'SubtitleExtensions',
  'TrimString',
  'Utf8NbChars',
  'Utf8NbBytes',
  'XmlEncode',
  'Defer',
  'XxHashBuffer',
  'XxHashFile',
  'CheckTaskDbModel',
  'ClearDatabaseKeepPlaylist',
  'ClearDatabase',
  'ReindexStaleCollations',
  'DateFromStr',
  'FilenameCollate',
]

foreach t : misc_tests
  test('Misc.' + t, misc_test_exe, args: t, suite: ['unittest', 'Misc'])
endforeach

db_model_test_exe = executable('db_model_tests', 'DbModelTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  cpp_args: '-DSRC_DIR="' + meson.project_source_root() + '"',
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

db_model_tests = [
  'NbTriggers',
  'Upgrade3to5',
  'Upgrade15to16',
  'Upgrade16to17',
  'Upgrade17to18',
  'Upgrade18to19Broken',
  'Upgrade18to19Noop',
  'Upgrade19to20',
  'Upgrade20to21',
  'Upgrade21to22',
  'Upgrade22to23',
  'Upgrade23to24',
  'Upgrade24to25',
  'Upgrade25to26',
  'Upgrade26to27',
  'Upgrade27to28',
  'Upgrade29to30',
  'Upgrade30to31',
  'Upgrade31to32',
  'Upgrade32to33',
  'Upgrade33to34',
  'Upgrade34to35',
  'Upgrade35to36',
  'Upgrade36to37',
  'Upgrade37to38',
  'Upgrade38to39',
  'Upgrade39to40',
]

foreach t : db_model_tests
  test('DbModel.' + t, db_model_test_exe, args: t, suite: ['unittest', 'DbModel'])
endforeach

artist_test_exe = executable('artist_tests', 'ArtistTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

artist_tests = [
  'Create',
  'ShortBio',
  'ArtworkMrl',
  'GetThumbnail',
  'Albums',
  'NbAlbums',
  'AllSongs',
  'GetAll',
  'GetAllNoAlbum',
  'UnknownAlbum',
  'MusicBrainzId',
  'Search',
  'SearchAfterDelete',
  'SortMedia',
  'SortMediaByAlbum',
  'SortAlbum',
  'Sort',
  'DeleteWhenNoAlbum',
  'UpdateNbTracks',
  'SortTracksMultiDisc',
  'CheckQuery',
  'SearchAlbums',
  'SearchTracks',
  'SearchAll',
  'CheckDbModel',
  'SortByNbAlbums',
  'SortByNbTracks',
  'SortByLastPlayedDate',
  'Public',
  'Favorite',
]

foreach t : artist_tests
  test('Artist.' + t, artist_test_exe, args: t, suite: ['unittest', 'Artist'])
endforeach

audio_track_test_exe = executable('audio_track_tests', 'AudioTrackTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

audio_track_tests = [
  'AddTrack',
  'GetSetProperties',
  'FetchTracks',
  'RemoveTracks',
  'CheckDbModel',
  'UnlinkExternalTrack',
]

foreach t : audio_track_tests
  test('AudioTrack.' + t, audio_track_test_exe, args: t, suite: ['unittest', 'AudioTrack'])
endforeach

bookmark_test_exe = executable('bookmark_tests', 'BookmarkTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

bookmark_tests = [
  'Create',
  'SetName',
  'SetDescription',
  'SetNameAndDesc',
  'List',
  'SortByName',
  'Delete',
  'UniqueTime',
  'Move',
  'DeleteAll',
  'CheckDbModel',
  'OrderByCreationDate',
  'Fetch',
  'FetchByTime',
  'DeleteMedia',
]

foreach t : bookmark_tests
  test('Bookmark.' + t, bookmark_test_exe, args: t, suite: ['unittest', 'Bookmark'])
endforeach

radio_test_exe = executable('radio_tests', 'RadioTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

radio_tests = [
  'CheckDbModel',
  'RecordAndList',
  'FractionIsClamped',
  'UnknownMediaIsRejected',
  'HistorySurvivesMediaRemoval',
  'HistorySurvivesWorkRemoval',
  'Rating',
  'RatingIsValidated',
  'BuiltinStation',
  'StationCrud',
  'StationNamesAreUnique',
  'HistorySurvivesStationRemoval',
]

foreach t : radio_tests
  test('Radio.' + t, radio_test_exe, args: t, suite: ['unittest', 'Radio'])
endforeach

radio_engine_test_exe = executable('radio_engine_tests', 'RadioEngineTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

radio_engine_tests = [
  'SkipRules',
  'ThumbsAndRatings',
  'ScoreStaysInRange',
  'WeightDoublesPerStar',
  'ChooseIndex',
  'ParseFilter',
  'EmptyLibrary',
  'PicksAWholeWork',
  'MovementsAreInOrder',
  'CategoryStation',
  'ComposerStation',
  'GenreStation',
  'GenreStationKeepsWholeWorks',
  'BadStations',
  'RepeatGuard',
  'RepeatGuardSkipsCount',
  'SmallStationStillPlays',
  'RatingsBiasTheDraw',
  'ThumbsMoveTheOdds',
  'RatingOverridesThumbs',
  'SameComposerIsLessLikely',
  'AnotherVersion',
]

foreach t : radio_engine_tests
  test('RadioEngine.' + t, radio_engine_test_exe, args: t, suite: ['unittest', 'RadioEngine'])
endforeach

chapter_test_exe = executable('chapter_tests', 'ChapterTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

chapter_tests = [
  'Create',
  'Fetch',
  'CheckDbModel',
]

foreach t : chapter_tests
  test('Chapter.' + t, chapter_test_exe, args: t, suite: ['unittest', 'Chapter'])
endforeach

discoverer_test_exe = executable('discoverer_tests', 'DiscovererTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

discoverer_tests = [
  'SimpleEnqueue',
  'FilterDoubleEnqueue',
  'DontFilterUnrelatedDoubleEnqueue',
  'ReduceDiscoverRemove',
  'RemoveWithPendingReload',
  'ReduceBanUnban',
  'InterruptDiscover',
  'InterruptReload',
]

foreach t : discoverer_tests
  test('Discoverer.' + t, discoverer_test_exe, args: t, suite: ['unittest', 'Discoverer'])
endforeach

file_test_exe = executable('file_tests', 'FileTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

file_tests = [
  'Create',
  'Remove',
  'GetMedia',
  'SetMrl',
  'UpdateFsInfo',
  'UpdateFsInfoLargeSize',
  'Exists',
  'CheckDbModel',
  'SetMediaId',
  'ByMrlNetwork',
]

foreach t : file_tests
  test('File.' + t, file_test_exe, args: t, suite: ['unittest', 'File'])
endforeach

folder_test_exe = executable('folder_tests', 'FolderTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep, threads_dep],
  build_by_default: false,
)

folder_tests = [
  'Add',
  'Load',
  'ReloadTruncatedFileSize',
  'InvalidPath',
  'List',
  'ListFolders',
  'NewFolderWithFile',
  'NewFileInSubFolder',
  'RemoveFileFromDirectory',
  'RemoveDirectory',
  'UpdateFile',
  'Ban',
  'DiscoverBanned',
  'BanAfterDiscovery',
  'RemoveFromBannedList',
  'BanTwice',
  'BanNonExistant',
  'UnbanNonExistant',
  'NoMediaBeforeDiscovery',
  'InsertNoMedia',
  'InsertNoMediaInRoot',
  'ReloadSubDir',
  'FetchRoots',
  'RemoveRootRoot',
  'RemoveRoot',
  'RemoveNonExistantRoot',
  'RemoveRootFolder',
  'NbMedia',
  'NbMediaDeletionTrigger',
  'IsIndexedDiscovered',
  'IsIndexedNonDiscovered',
  'IsIndexedMultipleMountpoint',
  'IsBannedFolderIndexed',
  'ListWithMedia',
  'SearchMedia',
  'ListSubFolders',
  'SearchFolders',
  'Name',
  'IsBanned',
  'BannedRoots',
  'CheckDbModel',
  'NbMediaAfterExternalInternalConversion',
  'Duration',
  'DurationOnInsert',
  'NbAudioOnUpdate',
  'SetPublic',
  'Favorite',
]

foreach t : folder_tests
  test('Folder.' + t, folder_test_exe, args: t, suite: ['unittest', 'Folder'])
endforeach

fs_utils_test_exe = executable('fs_utils_tests', 'FsUtilsTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

fs_utils_tests = [
  'extension',
  'directory',
  'directoryName',
  'fileName',
  'firstFolder',
  'removePath',
  'parentFolder',
  'toMrl',
  'splitPath',
  'stripExtension',
  'ToFolderPath',
]

foreach t : fs_utils_tests
  test('FsUtils.' + t, fs_utils_test_exe, args: t, suite: ['unittest', 'FsUtils'])
endforeach

genre_test_exe = executable('genre_tests', 'GenreTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

genre_tests = [
  'Create',
  'List',
  'ListAlbumTracks',
  'ListArtists',
  'ListAlbums',
  'Search',
  'SearchAfterDelete',
  'SortTracks',
  'Sort',
  'NbTracks',
  'CaseInsensitive',
  'SearchArtists',
  'SearchTracks',
  'SearchAlbums',
  'WithThumbnail',
  'CheckDbModel',
  'GetThumbnails',
  'ConvertToExternal',
  'Public',
  'Favorite',
]

foreach t : genre_tests
  test('Genre.' + t, genre_test_exe, args: t, suite: ['unittest', 'Genre'])
endforeach

composer_test_exe = executable('composer_tests', 'ComposerTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

composer_tests = [
  'Create',
  'FromName',
  'CaseInsensitive',
  'NbTracks',
  'Relink',
  'NormalizeName',
  'Mbid',
  'FoldName',
  'SortName',
  'DisplayName',
  'LeadingRoman',
  'SortBySurname',
  'Accents',
  'ListAll',
  'Search',
  'TracksWithoutWork',
  'Tracks',
]

foreach t : composer_tests
  test('Composer.' + t, composer_test_exe, args: t, suite: ['unittest', 'Composer'])
endforeach

conductor_test_exe = executable('conductor_tests', 'ConductorTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

conductor_tests = [
  'Create',
  'FromName',
  'Accents',
  'NbTracks',
  'Relink',
  'ListAndTracks',
]

foreach t : conductor_tests
  test('Conductor.' + t, conductor_test_exe, args: t, suite: ['unittest', 'Conductor'])
endforeach

ensemble_test_exe = executable('ensemble_tests', 'EnsembleTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

ensemble_tests = [
  'Create',
  'FromName',
  'Accents',
  'NbTracks',
  'Relink',
  'ListAndTracks',
]

foreach t : ensemble_tests
  test('Ensemble.' + t, ensemble_test_exe, args: t, suite: ['unittest', 'Ensemble'])
endforeach

label_test_exe = executable('label_tests', 'LabelTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

work_test_exe = executable('work_tests', 'WorkTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

work_tests = [
  'Create',
  'FromTitle',
  'CaseAndAccents',
  'PerComposer',
  'NbTracks',
  'Relink',
  'ListForComposer',
  'Tracks',
  'Catalogue',
  'SortByCatalogue',
  'SortByCategory',
  'Classify',
]

foreach t : work_tests
  test('Work.' + t, work_test_exe, args: t, suite: ['unittest', 'Work'])
endforeach

label_tests = [
  'Add',
  'Remove',
  'Files',
  'Delete',
  'CheckDbModel',
]

foreach t : label_tests
  test('Label.' + t, label_test_exe, args: t, suite: ['unittest', 'Label'])
endforeach

media_group_test_exe = executable('media_groups_tests', 'MediaGroupTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

media_group_tests = [
  'Create',
  'ListAll',
  'FetchOne',
  'Search',
  'FetchMedia',
  'SearchMedia',
  'UpdateNbMediaTypeChange',
  'UpdateNbMediaNoDelete',
  'SortByNbMedia',
  'FetchFromMedia',
  'Rename',
  'CheckDbModel',
  'Delete',
  'DeleteMedia',
  'DeleteEmpty',
  'CommonPattern',
  'AssignToGroups',
  'CreateFromMedia',
  'CreateWithUnknownMedia',
  'CheckFromMediaName',
  'RemoveMedia',
  'RegroupLocked',
  'ForcedSingletonRestrictions',
  'AddToForcedSingleton',
  'RenameForcedSingleton',
  'UpdateDuration',
  'OrderByDuration',
  'CreationDate',
  'OrderByCreationDate',
  'LastModificationDate',
  'OrderByLastModificationDate',
  'Destroy',
  'RegroupAll',
  'MergeAutoCreated',
  'KoreanTitles',
  'DontReturnExternalMedia',
  'InsertRemoveExternalMedia',
  'ConvertMediaToExternal',
  'ConvertExternalMediaType',
  'ChangeExternalMediaGroup',
  'NbSeen',
  'Favorite',
  'RefreshUnknownMediaWithVideo',
]

foreach t : media_group_tests
  test('MediaGroup.' + t, media_group_test_exe, args: t, suite: ['unittest', 'MediaGroup'])
endforeach

fetch_media_test_exe = executable('fetch_media_tests', 'FetchMediaTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep, threads_dep],
  build_by_default: false,
)

fetch_media_tests = [
  'FetchNonRemovable',
  'FetchRemovable',
  'FetchRemovableUnplugged',
]

foreach t : fetch_media_tests
  test('FetchMedia.' + t, fetch_media_test_exe, args: t, suite: ['unittest', 'FetchMedia'])
endforeach

media_test_exe = executable('media_tests', 'MediaTests.cpp',
  link_with: [medialib],
  objects: common_test_objs,
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep, threads_dep],
  build_by_default: false,
)

media_tests = [
  'Create',
  'Fetch',
  'Duration',
  'GetThumbnail',
  'SetProgress',
  'SetLastPositionNoDuration',
  'Rating',
  'Search',
  'SearchAndSort',
  'SearchAfterEdit',
  'SearchAfterDelete',
  'SearchByLabel',
  'SearchDiacritics',
  'SearchTracks',
  'SortByLastPlayedDate',
  'SearchWeirdPatterns',
  'ListByType',
  'Favorite',
  'History',
  'StreamHistory',
  'HistoryByType',
  'ClearHistory',
  'ClearHistoryByMediaType',
  'RemoveFromHistory',
  'HistorySearch',
  'HistorySearchByType',
  'SetReleaseDate',
  'SortByAlpha',
  'SortByAlphaDiacritics',
  'SortByReleaseDate',
  'SortByLastModifDate',
  'SortByFileSize',
  'SortByFilename',
  'SetType',
  'GetMetadata',
  'MetadataOverride',
  'MetadataUnset',
  'MetadataGetBatch',
  'SetBatch',
  'MetadataCheckDbModel',
  'ExternalMrl',
  'AddStream',
  'DuplicatedExternalMrl',
  'SetTitle',
  'SetMovement',
  'Pagination',
  'SortFilename',
  'CreateStream',
  'SearchExternal',
  'VacuumOldExternal',
  'VacuumNeverPlayedMedia',
  'RemoveExternal',
  'NbPlaylists',
  'SortByAlbum',
  'SetFilename',
  'SetPlayCount',
  'CheckDbModel',
  'SortByTrackId',
  'SortByAlbumReleaseDate',
  'SortByRating',
  'ForceTitle',
  'FetchInProgress',
  'FetchFromSubscriptions',
  'ConvertToExternal',
  'FlushUserProvidedThumbnails',
  'Lyrics',
  'ExternalMrlDifferentPorts',
  'MarkAsPlayed',
  'NbSubscriptions',
  'Description',
  'AddCachedMrl',
  'IsCached',
  'FilenameNumericalOrder',
]

foreach t : media_tests
  test('Media.' + t, media_test_exe, args: t, suite: ['unittest', 'Media'])
endforeach

movie_test_exe = executable('movie_tests', 'MovieTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

movie_tests = [
  'Create',
  'Fetch',
  'FetchAll',
  'SortByAlpha',
  'Search',
  'SetShortSummary',
  'SetImdbId',
  'AssignToFile',
  'CheckDbModel',
  'DeleteByMediaId',
]

foreach t : movie_tests
  test('Movie.' + t, movie_test_exe, args: t, suite: ['unittest', 'Movie'])
endforeach

playlist_test_exe = executable('playlist_tests', 'PlaylistTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

playlist_tests = [
  'Create',
  'CreateDuplicate',
  'Fetch',
  'DeletePlaylist',
  'SetName',
  'FetchAll',
  'Add',
  'Append',
  'AppendMany',
  'Insert',
  'InsertMany',
  'Move',
  'MoveMany',
  'Remove',
  'RemoveMany',
  'DeleteFile',
  'Search',
  'SearchAndSort',
  'SearchAfterDelete',
  'SearchAfterUpdate',
  'Sort',
  'AddDuplicate',
  'SearchMedia',
  'RemoveMedia',
  'ClearContent',
  'RemoveReAddMedia',
  'InsertRemoveDuplicateMedia',
  'AutoRemoveTask',
  'CheckDbModel',
  'IsReadOnly',
  'SortByCreationDate',
  'NbMedia',
  'Duration',
  'UpdateNbMediaOnInsertAndDelete',
  'UpdateNbMediaOnMediaRemoval',
  'UpdateNbMediaOnMediaTypeChange',
  'FilterByMediaType',
  'Public',
  'SortMediaRequest',
  'Favorite',
  'ImportExternalItemDurations',
]

foreach t : playlist_tests
  test('Playlist.' + t, playlist_test_exe, args: t, suite: ['unittest', 'Playlist'])
endforeach

removal_notifier_test_exe = executable('removal_notifier_tests', 'RemovalNotifierTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep, threads_dep],
  build_by_default: false,
)

removal_notifier_tests = [
  'DeleteOne',
  'DeleteBatch',
  'Flush',
  'ModifyPlaylists',
  'SubscriptionNewMedia',
  'SubscriptionRepublishedMedia',
]

foreach t : removal_notifier_tests
  test('RemovalNotifier.' + t, removal_notifier_test_exe, args: t, suite: ['unittest', 'RemovalNotifier'])
endforeach

show_test_exe = executable('show_tests', 'ShowTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

show_tests = [
  'Create',
  'Fetch',
  'SetReleaseDate',
  'SetShortSummary',
  'SetArtworkMrl',
  'SetTvdbId',
  'AddEpisode',
  'FetchShowFromEpisode',
  'SetEpisodeSummary',
  'SetEpisodeTvdbId',
  'ListAll',
  'ListEpisodes',
  'Search',
  'RemoveFromFts',
  'FileSetShowEpisode',
  'SearchEpisodes',
  'CheckDbModel',
  'CheckShowEpisodeDbModel',
  'NbEpisodes',
  'DeleteEpisodeByMediaId',
]

foreach t : show_tests
  test('Show.' + t, show_test_exe, args: t, suite: ['unittest', 'Show'])
endforeach

subtitle_track_test_exe = executable('subtitle_track_tests', 'SubtitleTrackTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

subtitle_track_tests = [
  'AddTrack',
  'FetchTracks',
  'RemoveTrack',
  'CheckDbModel',
  'UnlinkExternalTrack',
]

foreach t : subtitle_track_tests
  test('SubtitleTrack.' + t, subtitle_track_test_exe, args: t, suite: ['unittest', 'SubtitleTrack'])
endforeach

thumbnail_test_exe = executable('thumbnail_tests', 'ThumbnailTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

thumbnail_tests = [
  'Create',
  'MediaSetThumbnail',
  'TakeOwnership',
  'Update',
  'MarkFailure',
  'UnshareMedia',
  'UnshareArtist',
  'UpdateIsOwned',
  'CheckMultipleSizes',
  'AutoDelete',
  'AutoDeleteAfterEntityRemoved',
  'ShareThumbnail',
  'AutoDeleteAfterUnlink',
  'CheckDbModel',
  'NbAttempts',
  'OverridePersistentFailure',
  'UpdateAfterSuccessAndFailure',
  'ReplaceFailedThumbnail',
  'GenerateThumbnailTwice',
  'Cleanup',
  'RemoveCleanupRequests',
]

foreach t : thumbnail_tests
  test('Thumbnail.' + t, thumbnail_test_exe, args: t, suite: ['unittest', 'Thumbnail'])
endforeach

title_analyzer_test_exe = executable('title_analyzer_tests', 'TitleAnalyzerTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

title_analyzer_tests = [
  'SimpleTests',
  'RemovePatterns',
  'EpisodeNumber',
  'FullExtraction',
]

foreach t : title_analyzer_tests
  test('TitleAnalyzer.' + t, title_analyzer_test_exe, args: t, suite: ['unittest', 'TitleAnalyzer'])
endforeach

url_test_exe = executable('url_tests', 'UrlTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

url_tests = [
  'encode',
  'stripScheme',
  'scheme',
  'schemeIs',
  'Split',
  'toLocalPath',
  'Path',
  'Decode',
]

foreach t : url_tests
  test('Url.' + t, url_test_exe, args: t, suite: ['unittest', 'Url'])
endforeach

video_track_test_exe = executable('video_track_tests', 'VideoTrackTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

video_track_tests = [
  'AddTrack',
  'FetchTracks',
  'RemoveTrack',
  'CheckDbModel',
]

foreach t : video_track_tests
  test('VideoTrack.' + t, video_track_test_exe, args: t, suite: ['unittest', 'VideoTrack'])
endforeach

subscription_test_exe = executable('subscription_tests', 'SubscriptionTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

subscription_tests = [
  'Create',
  'FeedMetadata',
  'ListFromService',
  'ListFromMedia',
  'ChildSubscriptions',
  'ListMedia',
  'SearchMedia',
  'CheckDbModel',
  'CachedSize',
  'FetchUncached',
  'FetchUncachedAmongNewest',
  'MaxCachedMedia',
  'MaxCachedSize',
  'NewMediaNotify',
  'NbMedia',
  'SearchAllMedia',
  'Mrl',
  'EvictableMedia',
  'RefreshAlreadyScheduled',
  'RefreshStaleTask',
  'RefreshKeepsEpisodes',
  'RefreshOnlyLinksNewEpisodes',
  'RemoveMediaIfStaleKeepsMediaWithProgress',
  'RemoveMediaIfStaleKeepsCachedMedia',
  'RemoveStaleMediaUpdatesCounters',
  'RefreshUpdatesEpisodeMetadata',
  'RefreshRepublishedEpisode',
]

foreach t : subscription_tests
  test('Subscription.' + t, subscription_test_exe, args: t, suite: ['unittest', 'Subscription'])
endforeach

subscription_episode_test_exe = executable('subscription_episode_tests', 'SubscriptionEpisodeTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

subscription_episode_tests = [
  'Create',
  'FetchFromMedia',
  'MultipleSubscriptions',
  'NoEpisode',
  'DeleteOnMediaDeletion',
  'DeleteByMediaId',
  'CheckDbModel',
]

foreach t : subscription_episode_tests
  test('SubscriptionEpisode.' + t, subscription_episode_test_exe, args: t, suite: ['unittest', 'SubscriptionEpisode'])
endforeach

service_test_exe = executable('service_tests', 'ServiceTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

service_tests = [
  'FetchCreate',
  'CheckDbModel',
  'AutoDownload',
  'NewMediaNotification',
  'MaxCachedSize',
  'NbSubscriptions',
  'NbUnplayedMedia',
  'NbMediaWithPlayedMedia',
  'ListMedia',
  'Search',
  'SearchMedia',
]

foreach t : service_tests
  test('Service.' + t, service_test_exe, args: t, suite: ['unittest', 'Service'])
endforeach

cache_worker_test_exe = executable('cache_worker_tests', 'CacheWorkerTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep, threads_dep],
  build_by_default: false,
)

cache_worker_tests = [
  'SignalBusyOnStart',
  'RetryCancelledPass',
  'RetryTimedOutEpisode',
  'CacheEpisodeLinkedDuringPass',
  'KeepCachedFilesOnStart',
  'KeepCacheOnRepeatedRequest',
  'CacheFolderFromConfig',
]

foreach t : cache_worker_tests
  test('CacheWorker.' + t, cache_worker_test_exe, args: t, suite: ['unittest', 'CacheWorker'])
endforeach

artwork_fetcher_test_exe = executable('artwork_fetcher_tests', 'ArtworkFetcherTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep, threads_dep],
  build_by_default: false,
)

artwork_fetcher_tests = [
  'KeepSharedEpisodeArtwork',
  'NoGeneratedEpisodeThumbnail',
  'DeletedEpisode',
]

foreach t : artwork_fetcher_tests
  test('ArtworkFetcher.' + t, artwork_fetcher_test_exe, args: t, suite: ['unittest', 'ArtworkFetcher'])
endforeach

sqlite_test_exe = executable('sqlite_tests', 'SqliteTests.cpp',
  objects: common_test_objs,
  link_with: [medialib],
  include_directories: [includes, test_include_dir],
  dependencies: [sqlite3_dep],
  build_by_default: false,
)

sqlite_tests = [
  'SanitizePattern',
  'RowAccess',
  'EmptyRow',
  'CachedStatementBindings',
  'InsertConstraints',
  'UpdateConstraints',
  'DeleteConstraints',
  'TemporaryStrings',
  'ScalarAndLists',
  'EmptyLists',
  'NestedLists',
  'NestedTemporaryStrings',
  'BindingErrors',
  'ParameterLimit',
]

foreach t : sqlite_tests
  test('Sqlite.' + t, sqlite_test_exe, args: t, suite: ['unittest', 'Sqlite'])
endforeach
