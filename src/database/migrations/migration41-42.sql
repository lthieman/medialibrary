Work::schema( Work::Table::Name, 42 ),

"ALTER TABLE " + Media::Table::Name + " ADD COLUMN work_id UNSIGNED INTEGER",

Work::trigger( Work::Triggers::UpdateOnMediaWorkIdChange, 42 ),
Work::trigger( Work::Triggers::UpdateIsPresent, 42 ),
Work::trigger( Work::Triggers::UpdateOnTrackDelete, 42 ),
Work::trigger( Work::Triggers::DeleteEmpty, 42 ),
