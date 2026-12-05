Ensemble::schema( Ensemble::Table::Name, 45 ),

"ALTER TABLE " + Media::Table::Name + " ADD COLUMN ensemble_id UNSIGNED INTEGER",

Ensemble::trigger( Ensemble::Triggers::UpdateOnMediaEnsembleIdChange, 45 ),
Ensemble::trigger( Ensemble::Triggers::UpdateIsPresent, 45 ),
Ensemble::trigger( Ensemble::Triggers::UpdateOnTrackDelete, 45 ),
Ensemble::trigger( Ensemble::Triggers::DeleteEmpty, 45 ),
