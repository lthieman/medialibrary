"CREATE TABLE " + Station::Table::Name +
"("
    "id_station INTEGER PRIMARY KEY AUTOINCREMENT,"
    "name TEXT NOT NULL,"
    "filter TEXT NOT NULL DEFAULT '',"
    "is_builtin BOOLEAN NOT NULL DEFAULT 0,"
    "creation_date UNSIGNED INTEGER NOT NULL,"
    "UNIQUE(name) ON CONFLICT FAIL"
")",
PlayEvent::schema( PlayEvent::Table::Name, 50 ),
PlayEvent::index( PlayEvent::Indexes::Work, 50 ),
PlayEvent::index( PlayEvent::Indexes::Media, 50 ),
PlayEvent::index( PlayEvent::Indexes::Station, 50 ),
