#include "ImageDownloadTask.hpp"
#include "../network/HttpClient.hpp"
#include "../network/HttpRequest.hpp"
#include "../network/HttpResponse.hpp"
#include <Windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <iostream>
#include <limits>
#include <utility>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

namespace MeowTV
{
    ImageDownloadTask::ImageDownloadTask(std::string url, Completion completion) :
        m_Url(std::move(url)),
        m_Completion(std::move(completion))
    {
        m_Result.Url = m_Url;
    }

    void ImageDownloadTask::Execute()
    {
        m_Result.Url = m_Url;
        if (IsCancellationRequested())
            return;

        m_Result = DownloadAndDecode();
        m_Result.Url = m_Url;
    }

    void ImageDownloadTask::Complete()
    {
        // Deliver failures as well as successes so callers can clear the
        // request's pending state without retrying every frame.
        if (m_Completion)
        {
            m_Completion(std::move(m_Result));
            m_Completion = {};
        }
    }

    DownloadedImage ImageDownloadTask::DownloadAndDecode()
    {
        DownloadedImage result;
        result.Url = m_Url;

        if (m_Url.empty() || IsCancellationRequested())
            return result;

        HttpClient client;
        HttpRequest request;
        request.Url = m_Url;
        request.Timeout = 15L;
        request.ConnectTimeout = 6L;
        request.Verbose = false;
        request.CancellationFlag = &CancellationFlag();
        request.Headers.Set("User-Agent", "MeowTV/1.0");
        request.Headers.Set("Accept", "image/*,*/*;q=0.8");

        const HttpResponse response = client.Send(request);
        if (IsCancellationRequested() ||
            !response.Success() ||
            response.Body.empty() ||
            response.Body.size() > std::numeric_limits<DWORD>::max())
        {
            std::clog << "[MeowTV][ImageDownload] Request failed"
                << " url=" << m_Url
                << " status=" << response.StatusCode
                << " transport=" << response.TransportCode
                << " error=\"" << response.TransportError << "\""
                << " bytes=" << response.Body.size()
                << " effective_url=" << response.EffectiveUrl
                << '\n';
            return result;
        }

        const HRESULT comResult = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        if (FAILED(comResult) && comResult != RPC_E_CHANGED_MODE)
            return result;
        const bool uninitializeCom = SUCCEEDED(comResult);

        const char* decodeStage = "Create WIC factory";
        HRESULT decodeHr = S_OK;
        do
        {
            Microsoft::WRL::ComPtr<IWICImagingFactory> factory;
            decodeHr = CoCreateInstance(
                CLSID_WICImagingFactory,
                nullptr,
                CLSCTX_INPROC_SERVER,
                IID_PPV_ARGS(&factory));
            if (FAILED(decodeHr))
                break;

            decodeStage = "Create WIC stream";
            Microsoft::WRL::ComPtr<IWICStream> stream;
            decodeHr = factory->CreateStream(&stream);
            if (FAILED(decodeHr))
                break;

            decodeStage = "Initialize WIC stream from response";
            decodeHr = stream->InitializeFromMemory(
                reinterpret_cast<BYTE*>(
                    const_cast<char*>(response.Body.data())),
                static_cast<DWORD>(response.Body.size()));
            if (FAILED(decodeHr))
                break;

            decodeStage = "Create image decoder";
            Microsoft::WRL::ComPtr<IWICBitmapDecoder> decoder;
            decodeHr = factory->CreateDecoderFromStream(
                stream.Get(), nullptr, WICDecodeMetadataCacheOnLoad, &decoder);
            if (FAILED(decodeHr))
                break;

            decodeStage = "Read image frame";
            Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frame;
            decodeHr = decoder->GetFrame(0, &frame);
            if (FAILED(decodeHr))
                break;

            UINT width = 0;
            UINT height = 0;
            decodeStage = "Read image dimensions";
            decodeHr = frame->GetSize(&width, &height);
            if (FAILED(decodeHr) || width == 0 || height == 0)
                break;

            // WIC CopyPixels takes both stride and buffer size as UINT values.
            // Keep only the arithmetic/API limits; do not reject images based
            // on an arbitrary maximum dimension or megapixel count.
            constexpr std::uint64_t MaxWicBufferSize =
                std::numeric_limits<UINT>::max();
            const std::uint64_t pixelCount =
                static_cast<std::uint64_t>(width) * height;
            if (width > std::numeric_limits<UINT>::max() / 4u ||
                pixelCount > MaxWicBufferSize / 4u ||
                pixelCount * 4u > std::numeric_limits<std::size_t>::max())
            {
                std::clog << "[MeowTV][ImageDownload] Image exceeds WIC buffer limits"
                    << " url=" << m_Url
                    << " width=" << width
                    << " height=" << height
                    << '\n';
                break;
            }

            decodeStage = "Create pixel format converter";
            Microsoft::WRL::ComPtr<IWICFormatConverter> converter;
            decodeHr = factory->CreateFormatConverter(&converter);
            if (FAILED(decodeHr))
                break;

            decodeStage = "Convert image to RGBA";
            decodeHr = converter->Initialize(
                frame.Get(), GUID_WICPixelFormat32bppRGBA,
                WICBitmapDitherTypeNone, nullptr, 0.0,
                WICBitmapPaletteTypeCustom);
            if (FAILED(decodeHr))
                break;

            result.Width = static_cast<int>(width);
            result.Height = static_cast<int>(height);
            result.Pixels.resize(
                static_cast<std::size_t>(width) * height * 4u);

            decodeStage = "Copy decoded pixels";
            decodeHr = converter->CopyPixels(
                nullptr, width * 4u,
                static_cast<UINT>(result.Pixels.size()), result.Pixels.data());
            if (FAILED(decodeHr))
            {
                result.Pixels.clear();
                result.Width = 0;
                result.Height = 0;
            }
        } while (false);

        if (result.Pixels.empty() && !IsCancellationRequested())
        {
            std::clog << "[MeowTV][ImageDownload] Decode failed"
                << " url=" << m_Url
                << " stage=\"" << decodeStage << "\""
                << " hr=0x" << std::hex
                << static_cast<unsigned long>(decodeHr) << std::dec
                << " status=" << response.StatusCode
                << " bytes=" << response.Body.size()
                << " content_type=\""
                << response.Headers.Get("Content-Type") << "\""
                << '\n';
        }

        if (uninitializeCom)
            CoUninitialize();

        if (IsCancellationRequested())
        {
            result.Pixels.clear();
            result.Width = 0;
            result.Height = 0;
        }

        return result;
    }
}
