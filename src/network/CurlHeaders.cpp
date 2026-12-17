#include "CurlHeaders.hpp"
#include "../network/HttpHeaders.hpp"
#include <curl/curl.h>

namespace MeowTV
{
    CurlHeaders::~CurlHeaders()
    {
        if (m_List)
            curl_slist_free_all(m_List);
    }

    void CurlHeaders::Add(const HttpHeaders& headers)
    {
        for (const auto& [name, value] : headers)
        {
            m_List = curl_slist_append(m_List, (name + ": " + value).c_str());
        }
    }

    curl_slist* CurlHeaders::Get() const
    {
        return m_List;
    }
}