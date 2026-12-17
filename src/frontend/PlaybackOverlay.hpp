#pragma once
#include "itemdetails/ItemDetailsBuilder.hpp"
#include <memory>
#include <string>

namespace MeowTV
{
    class Application;
    class LibraryItem;
    
    namespace Views
    {
        class PlaybackOverlay final
        {
        public:
            explicit PlaybackOverlay(Application& app);
            ~PlaybackOverlay();

            void Draw();

        private:
            void DrawPlaybackItemDetails();
            void DrawPlaybackLiveItemDetails(
                float bottom, float availableWidth, float rightLimit);

            void ResetImage();
            void SetItem(std::shared_ptr<LibraryItem> item);
            void UpdatePoster(const std::string& posterUrl);

            Application& m_App;
            ItemDetailsBuilder* m_Builder = nullptr;
            std::shared_ptr<LibraryItem> m_Item;
            ItemDetails m_PlaybackItemDetails;
            std::string m_ImageUrl;
            unsigned int m_Texture = 0;
            unsigned int m_FallbackTexture = 0;
            int m_ImageWidth = 0;
            int m_ImageHeight = 0;
            bool m_ImageRequestStarted = false;
            bool m_ImageRequestCompleted = false;
            bool m_DetailsLoaded = false;
            bool m_XtreamMovieDetailsLoaded = false;
        };
    }
}
