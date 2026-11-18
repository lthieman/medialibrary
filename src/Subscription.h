/*****************************************************************************
 * Media Library
 *****************************************************************************
 * Copyright (C) 2022-2026 Hugo Beauzée-Luyssen, Videolabs, VideoLAN
 *
 * Authors: Hugo Beauzée-Luyssen <hugo@beauzee.fr>
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with this program; if not, write to the Free Software Foundation,
 * Inc., 51 Franklin Street, Fifth Floor, Boston MA 02110-1301, USA.
 *****************************************************************************/

#pragma once

#include <string>
#include <unordered_set>
#include "medialibrary/ISubscription.h"
#include "database/DatabaseHelpers.h"
#include "Service.h"

namespace medialibrary
{

class ICacher;

class Subscription : public ISubscription, public DatabaseHelpers<Subscription>
{
public:
    struct Table
    {
        static const std::string Name;
        static const std::string PrimaryKeyColumn;
        static int64_t Subscription::*const PrimaryKey;
    };
    struct FtsTable
    {
        static const std::string Name;
    };
    struct MediaRelationTable
    {
        static const std::string Name;
    };

    enum class Triggers : uint8_t
    {
        PropagateTaskDeletion,
        IncrementCachedSize,
        DecrementCachedSize,
        DecrementCachedSizeOnRemoval,
        /*
         * Increment/decrement unplayed media when inserting/removing from the
         * subscription table
         */
        IncrementMediaCounters,
        DecrementMediaCounters,
        /*
         * This trigger handles the media removal. We can't implement this as part
         * of the regular DecrementMediaCounters trigger since when the media
         * gets removed from the relation table following a delete, we can't know
         * its play count.
         */
        DecrementMediaCountersOnDestroy,
        /* Handle play_count changes in the media table */
        UpdateUnplayedMedia,
        InsertFts,
        UpdateFts,
        DeleteFts,
    };

    enum class Indexes : uint8_t
    {
        ServiceId,
        RelationMediaId,
        RelationSubscriptionId,
    };

public:
    struct Metadata
    {
        std::string description;
        std::string author;
        std::string website;
        std::string copyright;
        std::string language;
    };

    Subscription( MediaLibraryPtr ml, sqlite::Row& row );
    Subscription(MediaLibraryPtr ml, IService::Type service, std::string name,
                 std::string artworkMRL, int64_t parentId, Metadata metadata = {});

    virtual int64_t id() const override;
    virtual IService::Type service() const override;
    virtual const std::string& name() const override;
    virtual Query<ISubscription> childSubscriptions( const QueryParameters* params ) const override;
    virtual SubscriptionPtr parent() override;
    virtual Query<IMedia> media( const QueryParameters* params ) const override;
    virtual Query<IMedia> search( const std::string&, const QueryParameters* ) const override;
    virtual uint64_t cachedSize() const override;
    virtual int32_t maxCachedMedia() const override;
    virtual bool setMaxCachedMedia( int32_t nbCachedMedia ) override;
    virtual int64_t maxCacheSize() const override;
    virtual bool setMaxCacheSize( int64_t maxCacheSize ) override;
    virtual int8_t newMediaNotification() const override;
    virtual bool setNewMediaNotification( int8_t value ) override;
    virtual uint32_t nbUnplayedMedia() const override;
    virtual uint32_t nbMedia() const override;
    virtual const std::string& mrl() const override;
    virtual const std::string& artworkMRL() const override;
    virtual const std::string& description() const override;
    virtual const std::string& author() const override;
    virtual const std::string& website() const override;
    virtual const std::string& copyright() const override;
    virtual const std::string& language() const override;
    virtual bool requestArtwork() override;

    /**
     * @brief updateMetadata Updates the metadata this subscription was created with
     *
     * This is meant to be invoked when a feed gets refreshed. The fields the
     * feed doesn't provide anymore are left untouched, as an incomplete refresh
     * would otherwise discard valid metadata.
     */
    bool updateMetadata( Metadata metadata );

    /**
     * @brief fetchArtwork Downloads this subscription's artwork and stores it
     *                     in the thumbnail folder.
     * @return true if the artwork is already local or was downloaded, false otherwise
     */
    bool fetchArtwork( ICacher& cacher );
    /**
     * @brief removeArtwork Removes the artwork file, if we own it.
     */
    void removeArtwork();
    /**
     * @brief allChildSubscriptions Returns all the descendants of this subscription
     */
    std::vector<std::shared_ptr<Subscription>> allChildSubscriptions() const;

private:
    bool artworkIsLocal() const;
    void listChildSubscriptions( std::vector<std::shared_ptr<Subscription>>& res ) const;

public:

    bool addMedia( Media& m );
    bool removeMedia( int64_t mediaId );
    bool refresh() override;
    std::shared_ptr<File> file() const;
    /**
     * @brief cachedMedia Returns all the cached media for this collection
     * @param evictableOnly If true, this function will only return media that are
     *                      considered safe to be evited
     * @return A query to access cached media
     *
     * The returned media will already be sorted by descending play_count and
     * ascending release_date, which is the order in which we should evict the
     * media from the cache: when removing something from cache we prioritize
     * media that were played the most and that were released as far as possible
     * in the past.
     * A media is considered safe for eviction if it was cached manually AND has
     * been played, or if it was automatically cached.
     */
    Query<Media> cachedMedia(bool evictableOnly) const;
    /**
     * @brief uncachedMedia Returns the uncached media in this collection
     * @param autoOnly If true, only the media not already handled by automatic
     *                 caching will be returned
     *
     * The returned media will be sorted by descending release date (from the most
     * recent to the oldest one, in term of release date as provided by the
     * subscription manifest)
     */
    std::vector<std::shared_ptr<Media>> uncachedMedia(bool autoOnly) const;
    /**
     * @brief prepareAutomaticCache Will mark all the media belonging to a
     * subscription as handled by the automatic cache pass, except the returned
     * ones.
     * @return The media the automatic cache pass is about to cache
     *
     * Once a media has been marked as handled by the automatic caching, it won't
     * be considered for automatic caching anymore.
     */
    std::vector<std::shared_ptr<Media>> prepareAutomaticCache();
    bool markCacheAsHandled( const Media& m );

    std::shared_ptr<Subscription> addChildSubscription( std::string name, std::string artworkMRL );

    std::unordered_set<int64_t> mediaIds() const;
    bool removeStaleMedia( const std::unordered_set<int64_t>& currentMediaIds );
    bool removeMediaIfStale( int64_t mediaId );

    static void createTable( sqlite::Connection* connection );
    static void createTriggers( sqlite::Connection* connection );
    static void createIndexes( sqlite::Connection* connection );
    static std::string schema( const std::string& name, uint32_t dbModel );
    static std::string trigger( Triggers trigger, uint32_t dbModel );
    static std::string triggerName( Triggers trigger, uint32_t dbModel );
    static std::string index( Indexes index, uint32_t dbModel );
    static std::string indexName( Indexes index, uint32_t dbModel );
    static bool checkDbModel( MediaLibraryPtr ml );
    static bool addMedia( MediaLibraryPtr ml, int64_t collectionId, int64_t mediaId );
    static bool markCacheAsUnhandled( MediaLibraryPtr ml, int64_t subscriptionId,
                                      int64_t mediaId );

    static std::shared_ptr<Subscription> create( MediaLibraryPtr ml, IService::Type service,
                                                 std::string name, std::string artworkMRL,
                                                 int64_t parentId, Metadata metadata = {} );
    static Query<ISubscription> fromService( MediaLibraryPtr ml, IService::Type service,
                                             const QueryParameters* params );
    static Query<ISubscription> searchInService( MediaLibraryPtr ml, IService::Type service,
                                                 const std::string& pattern,
                                                 const QueryParameters* params );

    static Query<ISubscription> fromMedia( MediaLibraryPtr ml, int64_t mediaId,
                                           const QueryParameters* params );
    static std::shared_ptr<Subscription> fromFile( MediaLibraryPtr ml, int64_t fileId );

private:
    static std::string orderBy( const QueryParameters* params );
    void reloadMediaCounters();

private:
    MediaLibraryPtr m_ml;
    int64_t m_id;
    IService::Type m_service;
    std::string m_name;
    int64_t m_parentId;
    uint64_t m_cachedSize;
    int32_t m_maxCachedMedia;
    int64_t m_maxCacheSize;
    int8_t m_newMediaNotification;
    uint32_t m_nbUnplayedMedia;
    uint32_t m_nbMedia;
    std::string m_artworkMRL;
    std::string m_description;
    std::string m_author;
    std::string m_website;
    std::string m_copyright;
    std::string m_language;
    bool m_artworkIsOwned;
    mutable std::string m_mrl;
};

}

