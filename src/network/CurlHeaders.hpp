#pragma once

struct curl_slist;

namespace MeowTV
{
    class HttpHeaders;

    class CurlHeaders
    {
    public:
        CurlHeaders() = default;
        ~CurlHeaders();

        void Add(const HttpHeaders& headers);
        curl_slist* Get() const;

    private:
        curl_slist* m_List{};
    };
}