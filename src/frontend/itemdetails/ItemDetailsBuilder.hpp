#pragma once
#include "ItemDetails.hpp"
#include <memory>

namespace MeowTV
{
    class Application;
    class LibraryItem;
    
    namespace Views
    {
        class ItemDetailsBuilder final
        {
        public:
            explicit ItemDetailsBuilder(Application& app);

            bool Build(const std::shared_ptr<LibraryItem>& item, ItemDetails& details);

        private:
            bool DrawM3ULive(const std::shared_ptr<LibraryItem>& item);

            bool DrawXtreamLive(const std::shared_ptr<LibraryItem>& item);
            bool DrawXtreamMovie(const std::shared_ptr<LibraryItem>& item);
            bool DrawXtreamSeries(const std::shared_ptr<LibraryItem>& item);
            bool DrawXtreamSeason(const std::shared_ptr<LibraryItem>& item);
            bool DrawXtreamEpisode(const std::shared_ptr<LibraryItem>& item);

            bool DrawMAGLive(const std::shared_ptr<LibraryItem>& item);
            bool DrawMAGMovie(const std::shared_ptr<LibraryItem>& item);
            bool DrawMAGSeries(const std::shared_ptr<LibraryItem>& item);
            bool DrawMAGSeason(const std::shared_ptr<LibraryItem>& item);
            bool DrawMAGEpisode(const std::shared_ptr<LibraryItem>& item);
            bool DrawMAGVodSeries(const std::shared_ptr<LibraryItem>& item);
            bool DrawMAGVodSeason(const std::shared_ptr<LibraryItem>& item);
            bool DrawMAGVodEpisode(const std::shared_ptr<LibraryItem>& item);

            Application& m_App;
            ItemDetails* m_Details = nullptr;
        };
    }
}
