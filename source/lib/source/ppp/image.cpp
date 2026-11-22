#include <ppp/image.hpp>

#include <bit>
#include <ranges>

#include <dla/scalar_math.h>

#include <imageinfo.hpp>

#include <opencv2/img_hash.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/opencv.hpp>

#include <ppp/svg/util.hpp>

#include <ppp/profile/profile.hpp>

namespace pngcrc
{
static uint32_t CRC(const uchar* buf, int len)
{
    static constexpr auto c_CrcTable{
        []()
        {
            std::array<uint32_t, 256> crc_table_bld{};
            for (int32_t n = 0; n < 256; n++)
            {
                uint32_t c{ static_cast<uint32_t>(n) };
                for (int32_t k = 0; k < 8; k++)
                {
                    if (c & 1)
                    {
                        c = 0xedb88320L ^ (c >> 1);
                    }
                    else
                    {
                        c = c >> 1;
                    }
                }
                crc_table_bld[n] = c;
            }
            return crc_table_bld;
        }()
    };
    static constexpr auto c_CrcImpl{
        [](uint32_t crc, const uchar* buf, int len)
        {
            uint32_t c{ crc };
            for (int32_t n = 0; n < len; n++)
            {
                c = c_CrcTable[(c ^ buf[n]) & 0xff] ^ (c >> 8);
            }
            return c;
        }
    };
    return c_CrcImpl(0xffffffffL, buf, len) ^ 0xffffffffL;
}
} // namespace pngcrc

ImageMetaData ImageMetaData::Rotate(Rotation rotation) const
{
    switch (rotation)
    {
    case Rotation::Degree90:
        [[fallthrough]];
    case Rotation::Degree180:
        return ImageMetaData{
            .m_Size{ dla::rotl(m_Size) },
        };
    case Rotation::Degree270:
        [[fallthrough]];
    default:
        return *this;
    }
}
ImageMetaData ImageMetaData::RotateInverse(Rotation rotation) const
{
    return Rotate(rotation);
}

Pixel ImageMetaData::Width() const
{
    return m_Size.x;
}
Pixel ImageMetaData::Height() const
{
    return m_Size.y;
}
float ImageMetaData::AspectRatio() const
{
    return m_Size.x / m_Size.y;
}
PixelDensity ImageMetaData::Density(::Size real_size) const
{
    const auto [w, h]{ m_Size.pod() };
    const auto [bw, bh]{ (real_size).pod() };

    // Safety check: if real_size is very small or zero, return a reasonable default
    if (bw <= 0_m || bh <= 0_m)
    {
        return PixelDensity{ 96.0f }; // Default DPI value
    }

    return dla::math::min(w / bw, h / bh);
}

Image::Image(cv::Mat impl)
    : m_Impl{ std::move(impl) }
{
    TRACY_AUTO_SCOPE();
}

Image::~Image()
{
    TRACY_AUTO_SCOPE();
    Release();
}

Image::Image(Image&& rhs)
{
    *this = std::move(rhs);
}
Image::Image(const Image& rhs)
{
    *this = rhs;
}

Image& Image::operator=(Image&& rhs)
{
    TRACY_AUTO_SCOPE();
    m_Impl = std::move(rhs.m_Impl);
    return *this;
}
Image& Image::operator=(const Image& rhs)
{
    TRACY_AUTO_SCOPE();
    m_Impl = rhs.m_Impl.clone();
    return *this;
}

Image Image::Read(const fs::path& path)
{
    TRACY_AUTO_SCOPE();

    Image img{};
    img.m_Impl = cv::imread(path.string().c_str(), cv::IMREAD_UNCHANGED);

    switch (img.m_Impl.depth())
    {
    case CV_8U:
        break;
    case CV_16U:
        img.m_Impl.convertTo(img.m_Impl, CV_MAKETYPE(CV_8U, img.m_Impl.channels()), 1 / 256.0f);
        break;
    default:
        return {};
    }
    return img;
}

bool Image::Write(const fs::path& path, std::optional<int32_t> png_compression, std::optional<int32_t> jpg_quality) const
{
    TRACY_AUTO_SCOPE();

    const fs::path ext{ path.extension() };
    if (ext == ".png")
    {
        std::vector<int> png_params;
        if (png_compression.has_value())
        {
            png_params = {
                cv::IMWRITE_PNG_COMPRESSION,
                png_compression.value(),
                cv::IMWRITE_PNG_STRATEGY,
                cv::IMWRITE_PNG_STRATEGY_DEFAULT,
            };
        }

        return cv::imwrite(path.string().c_str(), m_Impl, png_params);
    }
    else if (ext == ".jpg")
    {
        std::vector<int> jpg_params;
        if (jpg_quality.has_value())
        {
            jpg_params = {
                cv::IMWRITE_JPEG_QUALITY,
                jpg_quality.value(),
            };
        }

        return cv::imwrite(path.string().c_str(), m_Impl, jpg_params);
    }
    else
    {
        return cv::imwrite(path.string().c_str(), m_Impl);
    }
}

bool Image::Write(const fs::path& path, std::optional<int32_t> png_compression, std::optional<int32_t> jpg_quality, ::Size dimensions) const
{
    TRACY_AUTO_SCOPE();

    const fs::path ext{ path.extension() };
    if (ext == ".png")
    {
        std::vector<int> png_params;
        if (png_compression.has_value())
        {
            png_params = {
                cv::IMWRITE_PNG_COMPRESSION,
                png_compression.value(),
                cv::IMWRITE_PNG_STRATEGY,
                cv::IMWRITE_PNG_STRATEGY_DEFAULT,
            };
        }

        const PixelDensity density{ Density(dimensions) };

        std::vector<uchar> buf;
        if (cv::imencode(".png", m_Impl, buf, png_params))
        {
            // Squeeze in a pHYs chunk that contains dpi
            {
                // Find first IDAT section ...
                size_t idat_idx{};
                for (size_t j = 0; j < buf.size() - 4; j++)
                {
                    if (std::string_view{ reinterpret_cast<std::string_view::value_type*>(&buf[j]), 4 } == "IDAT")
                    {
                        idat_idx = j - 4;
                        break;
                    }
                }

                // Create pHYs chunk...
                struct
                {
                    uint32_t m_Size;
                    std::array<char, 4> m_Name;
                    uint32_t m_DotsPerMeterX;
                    uint32_t m_DotsPerMeterY;
                    uint8_t m_Unit;
                } const phys_chunk{
                    std::byteswap(9u),
                    { 'p', 'H', 'Y', 's' },
                    std::byteswap(static_cast<uint32_t>(density.value)),
                    std::byteswap(static_cast<uint32_t>(density.value)),
                    1, // this just means meter
                };

                // size + name + data + padding
                static constexpr uint32_t c_PhysChunkSize{ 4 + 4 + 9 };
                // chunk + padding
                static_assert(sizeof(phys_chunk) == c_PhysChunkSize + 3);
                // verify padding is at the end ...
                static_assert(offsetof(decltype(phys_chunk), m_Unit) == c_PhysChunkSize - 1);

                // only the name and data
                const auto* crc_data{ reinterpret_cast<const uchar*>(&phys_chunk) + 4 };
                const auto crc_data_size{ c_PhysChunkSize - 4 };
                const uint32_t crc{ std::byteswap(pngcrc::CRC(crc_data, crc_data_size)) };

                // chunk + crc
                std::array<uchar, c_PhysChunkSize + 4> phys_buf;
                std::memcpy(phys_buf.data(), &phys_chunk, c_PhysChunkSize);
                std::memcpy(phys_buf.data() + c_PhysChunkSize, &crc, 4);
                buf.insert(buf.begin() + idat_idx, phys_buf.begin(), phys_buf.end());
            }

            if (FILE * file{ fopen(path.string().c_str(), "wb") })
            {
                fwrite(buf.data(), 1, buf.size(), file);
                fclose(file);
            }

            cv::imdecode(buf, cv::IMREAD_UNCHANGED);

            return true;
        }

        return false;
    }
    else if (ext == ".jpg" || ext == ".jpeg" || ext == ".jpe")
    {
        std::vector<int> jpg_params;
        if (jpg_quality.has_value())
        {
            jpg_params = {
                cv::IMWRITE_JPEG_QUALITY,
                jpg_quality.value(),
            };
        }

        const PixelDensity dpi{ Density(dimensions) * 1_in / 1_m };

        std::vector<uchar> buf;
        if (cv::imencode(".jpg", m_Impl, buf, jpg_params))
        {
            {
                // Write the pixel density into the APP0 chunk that OpenCV wrote...
                assert(buf[0] == 0xff);
                assert(buf[1] == 0xd8);
                assert(buf[2] == 0xff);
                assert(buf[3] == 0xe0);

                // Not declaring a struct here because I can't be arsed to pack it tightly
                uint8_t* units{ reinterpret_cast<uint8_t*>(buf.data() + 4 + 9) };
                uint16_t* x_density{ reinterpret_cast<uint16_t*>(buf.data() + 4 + 9 + 1) };
                uint16_t* y_density{ reinterpret_cast<uint16_t*>(buf.data() + 4 + 9 + 1 + 2) };

                *units = 1; // 0: pixel ratio only, 1: DPI, 2: dots per cm
                *x_density = std::byteswap(static_cast<uint16_t>(dpi.value));
                *y_density = *x_density;
            }

            if (FILE * file{ fopen(path.string().c_str(), "wb") })
            {
                fwrite(buf.data(), 1, buf.size(), file);
                fclose(file);
            }

            return true;
        }

        return false;
    }
    else
    {
        return cv::imwrite(path.string(), m_Impl);
    }
}

Image Image::Decode(const EncodedImage& buffer)
{
    return Decode(EncodedImageView{ buffer });
}

Image Image::Decode(EncodedImageView buffer)
{
    TRACY_AUTO_SCOPE();

    Image img{};
    cv::InputArray cv_buffer{ reinterpret_cast<const uchar*>(buffer.data()),
                              static_cast<int>(buffer.size()) };
    img.m_Impl = cv::imdecode(cv_buffer, cv::IMREAD_UNCHANGED);
    return img;
}

ImageMetaData Image::ReadMetaData(const fs::path& path)
{
    const auto info{ imageinfo::parse<imageinfo::FilePathReader>(path.string()) };
    return ImageMetaData{
        .m_Size{
            static_cast<float>(info.size().width) * 1_pix,
            static_cast<float>(info.size().height) * 1_pix,
        },
    };
}

ImageMetaData Image::DecodeMetaData(const EncodedImage& buffer)
{
    return DecodeMetaData(EncodedImageView{ buffer });
}

ImageMetaData Image::DecodeMetaData(EncodedImageView buffer)
{
    const imageinfo::RawData raw_data{ buffer.data(), buffer.size() };
    const auto info{ imageinfo::parse<imageinfo::RawDataReader>(raw_data) };
    return ImageMetaData{
        .m_Size{
            static_cast<float>(info.size().width) * 1_pix,
            static_cast<float>(info.size().height) * 1_pix,
        },
    };
}

Image Image::PlainColor(PixelSize size, ColorRGB8 color)
{
    TRACY_AUTO_SCOPE();

    const int rows{ static_cast<int>(size.x / 1_pix) };
    const int cols{ static_cast<int>(size.y / 1_pix) };

    Image img{};
    img.m_Impl = cv::Mat{ rows, cols, CV_8UC4, cv::Scalar{
                                                   static_cast<float>(color.b),
                                                   static_cast<float>(color.g),
                                                   static_cast<float>(color.r),
                                               } };
    return img;
}

Image Image::PlainColor(PixelSize size, ColorRGBA8 color)
{
    TRACY_AUTO_SCOPE();

    const int rows{ static_cast<int>(size.x / 1_pix) };
    const int cols{ static_cast<int>(size.y / 1_pix) };

    Image img{};
    img.m_Impl = cv::Mat{ rows, cols, CV_8UC4, cv::Scalar{
                                                   static_cast<float>(color.b),
                                                   static_cast<float>(color.g),
                                                   static_cast<float>(color.r),
                                                   static_cast<float>(color.a),
                                               } };
    return img;
}

EncodedImage Image::EncodePng(std::optional<int32_t> compression) const
{
    TRACY_AUTO_SCOPE();

    // Safety check: if image is empty, return empty buffer
    if (m_Impl.empty())
    {
        return {};
    }

    std::vector<int> png_params;
    if (compression.has_value())
    {
        png_params = {
            cv::IMWRITE_PNG_COMPRESSION,
            compression.value(),
            cv::IMWRITE_PNG_STRATEGY,
            cv::IMWRITE_PNG_STRATEGY_DEFAULT,
        };
    }

    std::vector<uchar> cv_buffer;
    if (cv::imencode(".png", m_Impl, cv_buffer, png_params))
    {
        EncodedImage out_buffer(cv_buffer.size(), std::byte{});
        std::memcpy(out_buffer.data(), cv_buffer.data(), cv_buffer.size());
        return out_buffer;
    }
    return {};
}

EncodedImage Image::EncodeJpg(std::optional<int32_t> quality) const
{
    TRACY_AUTO_SCOPE();

    // Safety check: if image is empty, return empty buffer
    if (m_Impl.empty())
    {
        return {};
    }

    std::vector<int> jpg_params;
    if (quality.has_value())
    {
        jpg_params = {
            cv::IMWRITE_JPEG_QUALITY,
            quality.value(),
        };
    }

    std::vector<uchar> cv_buffer;
    if (cv::imencode(".jpg", m_Impl, cv_buffer, jpg_params))
    {
        EncodedImage out_buffer(cv_buffer.size(), std::byte{});
        std::memcpy(out_buffer.data(), cv_buffer.data(), cv_buffer.size());
        return out_buffer;
    }
    return {};
}

Image::operator bool() const
{
    return !m_Impl.empty();
}

bool Image::Valid() const
{
    return static_cast<bool>(*this);
}

Image Image::Rotate(Rotation rotation) const
{
    TRACY_AUTO_SCOPE();

    Image img{};
    switch (rotation)
    {
    case Rotation::Degree90:
        cv::rotate(m_Impl, img.m_Impl, cv::ROTATE_90_CLOCKWISE);
        break;
    case Rotation::Degree180:
        cv::rotate(m_Impl, img.m_Impl, cv::ROTATE_180);
        break;
    case Rotation::Degree270:
        cv::rotate(m_Impl, img.m_Impl, cv::ROTATE_90_COUNTERCLOCKWISE);
        break;
    default:
        img = *this;
    }
    return img;
}

Image Image::RotateInverse(Rotation rotation) const
{
    TRACY_AUTO_SCOPE();

    Image img{};
    switch (rotation)
    {
    case Rotation::Degree90:
        cv::rotate(m_Impl, img.m_Impl, cv::ROTATE_90_COUNTERCLOCKWISE);
        break;
    case Rotation::Degree180:
        cv::rotate(m_Impl, img.m_Impl, cv::ROTATE_180);
        break;
    case Rotation::Degree270:
        cv::rotate(m_Impl, img.m_Impl, cv::ROTATE_90_CLOCKWISE);
        break;
    default:
        img = *this;
    }
    return img;
}

Image Image::Mirror(bool vertical, bool horizontal) const
{
    TRACY_AUTO_SCOPE();

    Image img{ *this };
    if (vertical && horizontal)
    {
        cv::flip(img.m_Impl, img.m_Impl, -1);
    }
    else if (vertical)
    {
        cv::flip(img.m_Impl, img.m_Impl, 0);
    }
    else if (horizontal)
    {
        cv::flip(img.m_Impl, img.m_Impl, 1);
    }
    return img;
}

Image Image::Crop(Pixel left, Pixel top, Pixel right, Pixel bottom) const
{
    TRACY_AUTO_SCOPE();

    const auto [w, h] = Size().pod();
    Image img{};
    img.m_Impl = m_Impl(
        cv::Range(static_cast<int>(top.value), static_cast<int>((h - bottom).value)),
        cv::Range(static_cast<int>(left.value), static_cast<int>((w - right).value)));
    return img;
}

Image Image::AddBlackBorder(Pixel left, Pixel top, Pixel right, Pixel bottom) const
{
    TRACY_AUTO_SCOPE();

    const auto border_color{ m_Impl.channels() == 4
                                 ? cv::Scalar(0, 0, 0, 255)
                                 : cv::Scalar(0, 0, 0) };

    Image img{};
    cv::copyMakeBorder(m_Impl,
                       img.m_Impl,
                       static_cast<int>(top.value),
                       static_cast<int>(bottom.value),
                       static_cast<int>(left.value),
                       static_cast<int>(right.value),
                       cv::BORDER_CONSTANT,
                       border_color);
    return img;
}

Image Image::AddReflectBorder(Pixel left, Pixel top, Pixel right, Pixel bottom) const
{
    TRACY_AUTO_SCOPE();

    Image img{};
    cv::copyMakeBorder(m_Impl,
                       img.m_Impl,
                       static_cast<int>(top.value),
                       static_cast<int>(bottom.value),
                       static_cast<int>(left.value),
                       static_cast<int>(right.value),
                       cv::BORDER_REFLECT,
                       0xFFFFFFFF);
    return img;
}

Image Image::AddExtendBorder(Pixel left, Pixel top, Pixel right, Pixel bottom) const
{
    TRACY_AUTO_SCOPE();

    Image img{};
    cv::copyMakeBorder(m_Impl,
                       img.m_Impl,
                       static_cast<int>(top.value),
                       static_cast<int>(bottom.value),
                       static_cast<int>(left.value),
                       static_cast<int>(right.value),
                       cv::BORDER_REPLICATE,
                       0xFFFFFFFF);
    return img;
}

Image Image::AddTransparentBorder(Pixel left, Pixel top, Pixel right, Pixel bottom) const
{
    TRACY_AUTO_SCOPE();

    Image img{ EnsureAlpha() };
    cv::copyMakeBorder(img.m_Impl,
                       img.m_Impl,
                       static_cast<int>(top.value),
                       static_cast<int>(bottom.value),
                       static_cast<int>(left.value),
                       static_cast<int>(right.value),
                       cv::BORDER_CONSTANT,
                       cv::Scalar(0, 0, 0, 0));
    return img;
}

Image Image::EnsureAlpha() const
{
    TRACY_AUTO_SCOPE();

    if (m_Impl.channels() == 4)
    {
        return Image{ m_Impl };
    }

    Image img{};
    cv::cvtColor(m_Impl, img.m_Impl, cv::COLOR_RGB2RGBA);
    return img;
}

Image Image::ApplyAlpha(const ColorRGB8& color) const
{
    TRACY_AUTO_SCOPE();

    if (m_Impl.channels() != 4)
    {
        return Image{ m_Impl };
    }

    std::vector<cv::Mat> out_channels;
    cv::split(m_Impl, out_channels);

    cv::Mat alpha{ std::move(out_channels.back()) };
    alpha.convertTo(alpha, CV_32FC1, 1.0f / 255);
    out_channels.pop_back();

    std::vector<cv::Mat> plain_colors{
        cv::Mat{ m_Impl.rows, m_Impl.cols, CV_32FC1, cv::Scalar{ static_cast<float>(color.b) } },
        cv::Mat{ m_Impl.rows, m_Impl.cols, CV_32FC1, cv::Scalar{ static_cast<float>(color.g) } },
        cv::Mat{ m_Impl.rows, m_Impl.cols, CV_32FC1, cv::Scalar{ static_cast<float>(color.r) } },
    };

    for (size_t i = 0; i < 3; ++i)
    {
        auto& channel{ out_channels[i] };
        auto& plain_color{ plain_colors[i] };

        cv::multiply(plain_color, cv::Scalar::all(1.0f) - alpha, plain_color);

        channel.convertTo(channel, CV_32FC1);
        cv::multiply(channel, alpha, channel);
        cv::add(channel, plain_color, channel);
        channel.convertTo(channel, CV_8UC1);
    }

    cv::Mat out_image;
    cv::merge(out_channels, out_image);

    return Image{ std::move(out_image) };
}

Image Image::RoundCorners(::Size real_size, ::Length corner_radius) const
{
    TRACY_AUTO_SCOPE();

    const auto corner_radius_pixels{ static_cast<int>(dla::math::floor(Density(real_size) * corner_radius) / 1_pix) };
    if (corner_radius_pixels == 0)
    {
        return *this;
    }

    cv::Mat mask{ m_Impl.rows, m_Impl.cols, CV_8UC1, cv::Scalar{ 0 } };
    {
        const cv::Point top_left_wide{ 0, corner_radius_pixels };
        const cv::Point bottom_right_wide{ m_Impl.cols, m_Impl.rows - corner_radius_pixels };
        const cv::Point top_left_tall{ corner_radius_pixels, 0 };
        const cv::Point bottom_right_tall{ m_Impl.cols - corner_radius_pixels, m_Impl.rows };
        const auto draw_rect{
            [&](const cv::Point& top_left, const cv::Point& bottom_right)
            {
                cv::rectangle(mask, top_left, bottom_right, cv::Scalar(255), cv::FILLED);
            },
        };
        draw_rect(top_left_wide, bottom_right_wide);
        draw_rect(top_left_tall, bottom_right_tall);

        const cv::Point top_left{ corner_radius_pixels, corner_radius_pixels };
        const cv::Point bottom_left{ m_Impl.cols - 1 - corner_radius_pixels, corner_radius_pixels };
        const cv::Point bottom_right{ m_Impl.cols - 1 - corner_radius_pixels, m_Impl.rows - 1 - corner_radius_pixels };
        const cv::Point top_right{ corner_radius_pixels, m_Impl.rows - 1 - corner_radius_pixels };
        const auto draw_arc{
            [&](const cv::Point& pos)
            {
                cv::circle(mask, pos, corner_radius_pixels, cv::Scalar(255), cv::FILLED, cv::LINE_AA);
            },
        };
        draw_arc(top_left);
        draw_arc(bottom_left);
        draw_arc(bottom_right);
        draw_arc(top_right);
    }

    std::vector<cv::Mat> out_channels;
    cv::split(m_Impl, out_channels);
    if (out_channels.size() != 4)
    {
        out_channels.push_back(std::move(mask));
    }
    else
    {
        cv::multiply(mask, out_channels[3], out_channels[3]);
    }

    cv::Mat out_impl;
    cv::merge(out_channels, out_impl);
    return Image{ out_impl };
}

Image Image::ClipSvg(const Svg& svg) const
{
    // For sub-pixel accuracy we can pass a shift parameter "s"
    // A coordinate is then treated as x * 2^-s
    static constexpr auto c_FractionalBits{ 16 };
    static constexpr float c_OneOverAlpha{ 1 << c_FractionalBits }; // 2^s

    using PixelAlignedPolygon = std::vector<cv::Point>;
    const auto polys{
        [](const Svg& svg,
           PixelSize size,
           uint32_t segment_resolution)
        {
            auto draw_bezier{
                [&](auto& points, const auto& from, const auto& to)
                {
                    const auto& p1{ from.m_Position };
                    const auto& p2{ from.m_NextHandle };
                    const auto& p3{ to.m_PrevHandle };
                    const auto& p4{ to.m_Position };

                    auto interpolate{
                        [](const auto& from, const auto& to, float percent)
                        {
                            const auto difference{ to - from };
                            return from + difference * percent;
                        }
                    };

                    for (size_t i = 1; i <= segment_resolution; i++)
                    {
                        const float alpha{ static_cast<float>(i) / segment_resolution };

                        const auto p12{ interpolate(p1, p2, alpha) };
                        const auto p23{ interpolate(p2, p3, alpha) };
                        const auto p34{ interpolate(p3, p4, alpha) };

                        const auto pa{ interpolate(p12, p23, alpha) };
                        const auto pb{ interpolate(p23, p34, alpha) };

                        const auto p{ interpolate(pa, pb, alpha) / svg.m_Size * size / 1_pix };

                        points.push_back(cv::Point{
                            static_cast<int>(p.x * c_OneOverAlpha),
                            static_cast<int>(p.y * c_OneOverAlpha),
                        });
                    }
                }
            };

            std::vector<PixelAlignedPolygon> polys{};
            for (const auto& bezier_curve : svg.m_Curves)
            {
                auto& poly{ polys.emplace_back() };
                if (bezier_curve.m_ControlPoints.empty())
                {
                    draw_bezier(poly,
                                bezier_curve.m_StartPoint,
                                bezier_curve.m_EndPoint);
                }
                else
                {
                    draw_bezier(poly,
                                bezier_curve.m_StartPoint,
                                bezier_curve.m_ControlPoints.front());
                    for (size_t i{ 0 }; i < bezier_curve.m_ControlPoints.size() - 1; i++)
                    {
                        draw_bezier(poly,
                                    bezier_curve.m_ControlPoints[i],
                                    bezier_curve.m_ControlPoints[i + 1]);
                    }
                    draw_bezier(poly,
                                bezier_curve.m_ControlPoints.back(),
                                bezier_curve.m_EndPoint);
                }
            }
            return polys;
        }(svg, Size(), 32)
    };

    cv::Mat mask{ m_Impl.rows, m_Impl.cols, CV_8UC1, cv::Scalar{ 0 } };
    cv::fillPoly(mask, polys, cv::Scalar{ 255 }, cv::LINE_AA, c_FractionalBits);

    std::vector<cv::Mat> out_channels;
    cv::split(m_Impl, out_channels);
    if (out_channels.size() != 4)
    {
        out_channels.push_back(std::move(mask));
    }
    else
    {
        cv::multiply(mask, out_channels[3], out_channels[3]);
    }

    cv::Mat out_impl;
    cv::merge(out_channels, out_impl);
    return Image{ out_impl };
}

Image Image::FillCorners(::Size real_size, ::Length corner_radius) const
{
    TRACY_AUTO_SCOPE();
    Image rounded{ RoundCorners(real_size, corner_radius) };
    return rounded.FillHoles();
}

Image Image::FillHoles() const
{
    TRACY_AUTO_SCOPE();

    if (m_Impl.channels() != 4)
    {
        return Image{ m_Impl };
    }

    const auto channels{
        [this]()
        {
            std::vector<cv::Mat> split;
            cv::split(m_Impl, split);
            return split;
        }()
    };

    const auto& a{ channels[3] };

    cv::Mat mask;
    cv::threshold(a, mask, 254, 255, cv::THRESH_BINARY_INV);

    const auto& b{ channels[0] };
    const auto& g{ channels[1] };
    const auto& r{ channels[2] };
    cv::Mat bgr;
    std::vector<cv::Mat> bgr_channels{ b, g, r };
    cv::merge(bgr_channels, bgr);

    static constexpr auto c_FillHolesImpl{
        [](cv::Mat& bgr, const cv::Mat& mask)
        {
            std::vector<std::vector<cv::Point>> contours;
            cv::findContours(mask, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);

            for (const auto& contour : contours)
            {
                const cv::Rect roi{ cv::boundingRect(contour) };

                // Add a 2-pixel padding for context to inpaint
                static constexpr int c_Padding{ 2 };
                const auto x{ std::max(0, roi.x - c_Padding) };
                const auto y{ std::max(0, roi.y - c_Padding) };
                const auto w{ std::min(bgr.cols - x, roi.width + (c_Padding * 2)) };
                const auto h{ std::min(bgr.rows - y, roi.height + (c_Padding * 2)) };
                const cv::Rect roi_padded{ x, y, w, h };

                cv::Mat bgr_local{ bgr(roi_padded) };
                cv::Mat mask_local{ mask(roi_padded) };

                static constexpr auto c_InpaintRadius{ 1.0 };

                cv::Mat inpainted_local;
                cv::inpaint(bgr_local, mask_local, inpainted_local, c_InpaintRadius, cv::INPAINT_TELEA);
                inpainted_local.copyTo(bgr_local);
            }
        }
    };
    c_FillHolesImpl(bgr, mask);

    const auto a_opaque{ cv::Mat::ones(a.size(), a.type()) * 255 };

    std::vector<cv::Mat> channels_filled;
    cv::split(bgr, channels_filled);
    channels_filled.push_back(a_opaque);

    cv::Mat img_filled;
    cv::merge(channels_filled, img_filled);

    return Image{ img_filled };
}

template<int Channels>
struct CubeFilter
{
    const cv::Mat& m_ColorCube;
    const cv::Mat& m_InputImg;
    cv::Mat& m_OutputImg;

    using element_t = std::conditional_t<Channels == 3, cv::Vec3b, cv::Vec4b>;

    void operator()(int idx)
    {
        const int x{ idx % m_InputImg.rows };
        const int y{ idx / m_InputImg.rows };
        const auto& col{ m_InputImg.at<element_t>(x, y) };

        auto& out_element{ m_OutputImg.at<element_t>(x, y) };
        out_element = col;

        const int cube_size_minus_one{ m_ColorCube.cols - 1 };
        const float r{ (static_cast<float>(col[2]) / 255) * cube_size_minus_one };
        const float g{ (static_cast<float>(col[1]) / 255) * cube_size_minus_one };
        const float b{ (static_cast<float>(col[0]) / 255) * cube_size_minus_one };

#ifdef NDEBUG
        // In Release we interpolate between the eight cube-elements

        const int r_lo{ static_cast<int>(std::floor(r)) };
        const int r_hi{ static_cast<int>(std::ceil(r)) };
        const float r_frac{ r - static_cast<float>(r_lo) };

        const int g_lo{ static_cast<int>(std::floor(g)) };
        const int g_hi{ static_cast<int>(std::ceil(g)) };
        const float g_frac{ g - static_cast<float>(g_lo) };

        const int b_lo{ static_cast<int>(std::floor(b)) };
        const int b_hi{ static_cast<int>(std::ceil(b)) };
        const float b_frac{ b - static_cast<float>(b_lo) };

        static constexpr auto c_LinearInterpolate{
            [](std::array<ColorRGB32f, 2> values, float alpha)
            {
                return values[0] * (1 - alpha) + values[1] * alpha;
            },
        };

        static constexpr auto c_BilinearInterpolate{
            [](std::array<ColorRGB32f, 4> values, std::array<float, 2> alphas)
            {
                const std::array interim_values{
                    c_LinearInterpolate(std::array{ values[0], values[1] }, alphas[0]),
                    c_LinearInterpolate(std::array{ values[2], values[3] }, alphas[0]),
                };
                return c_LinearInterpolate(interim_values, alphas[1]);
            },
        };

        static constexpr auto c_TrilinearInterpolate{
            [](std::array<ColorRGB32f, 8> values, std::array<float, 3> alphas)
            {
                const std::array interim_values{
                    c_BilinearInterpolate(std::array{ values[0], values[1], values[2], values[3] }, std::array{ alphas[0], alphas[1] }),
                    c_BilinearInterpolate(std::array{ values[4], values[5], values[6], values[7] }, std::array{ alphas[0], alphas[1] }),
                };
                return c_LinearInterpolate(interim_values, alphas[2]);
            },
        };

        auto color_at{
            [&](int r, int g, int b)
            {
                const auto v{ m_ColorCube.at<cv::Vec3b>(r, g, b) };
                return ColorRGB32f{
                    static_cast<float>(v[0]),
                    static_cast<float>(v[1]),
                    static_cast<float>(v[2]),
                };
            },
        };

        std::array corners{
            color_at(r_lo, g_lo, b_lo),
            color_at(r_hi, g_lo, b_lo),

            color_at(r_lo, g_hi, b_lo),
            color_at(r_hi, g_hi, b_lo),

            color_at(r_lo, g_lo, b_hi),
            color_at(r_hi, g_lo, b_hi),

            color_at(r_lo, g_hi, b_hi),
            color_at(r_hi, g_hi, b_hi),
        };

        const ColorRGB32f interpolated{ c_TrilinearInterpolate(corners, { r_frac, g_frac, b_frac }) };
        out_element[0] = static_cast<uchar>(interpolated.r);
        out_element[1] = static_cast<uchar>(interpolated.g);
        out_element[2] = static_cast<uchar>(interpolated.b);
#else
        // In Debug we just get the nearest element
        const auto res{ m_ColorCube.at<cv::Vec3b>((int)r, (int)g, (int)b) };
        out_element[0] = static_cast<uchar>(res[0]);
        out_element[1] = static_cast<uchar>(res[1]);
        out_element[2] = static_cast<uchar>(res[2]);
#endif
    }
};

Image Image::ApplyColorCube(const cv::Mat& color_cube) const
{
    TRACY_AUTO_SCOPE();

    if (m_Impl.channels() == 1)
    {
        return *this;
    }

    Image filtered{ *this };
    auto flat_range{ std::views::iota(0, m_Impl.rows * m_Impl.cols) };
    switch (m_Impl.channels())
    {
    case 3:
        std::for_each(flat_range.begin(), flat_range.end(), CubeFilter<3>{ color_cube, m_Impl, filtered.m_Impl });
        break;
    case 4:
        std::for_each(flat_range.begin(), flat_range.end(), CubeFilter<4>{ color_cube, m_Impl, filtered.m_Impl });
        break;
    default:
        break;
    }
    return filtered;
}

Image Image::Resize(PixelSize size) const
{
    TRACY_AUTO_SCOPE();

    Image img{};
    cv::resize(m_Impl, img.m_Impl, cv::Size(static_cast<int>(size.x.value), static_cast<int>(size.y.value)), cv::INTER_AREA);
    return img;
}

Image Image::CapDensity(::Size real_size, PixelDensity max_density) const
{
    const auto density{ Density(real_size) };
    if (density > max_density)
    {
        const auto new_size{ dla::round(Size() * (max_density / density)) };
        return Resize(new_size);
    }
    return *this;
}

Pixel Image::Width() const
{
    return Size().x;
}

Pixel Image::Height() const
{
    return Size().y;
}

PixelSize Image::Size() const
{
    return ::PixelSize{
        Pixel(static_cast<float>(m_Impl.cols)),
        Pixel(static_cast<float>(m_Impl.rows)),
    };
}

float Image::AspectRatio() const
{
    return static_cast<float>(m_Impl.cols) / m_Impl.rows;
}

PixelDensity Image::Density(::Size real_size) const
{
    return ImageMetaData{ Size() }.Density(real_size);
}

uint64_t Image::Hash() const
{
    TRACY_AUTO_SCOPE();

    cv::Mat hash;
    cv::img_hash::pHash(m_Impl, hash);
    return *reinterpret_cast<uint64_t*>(hash.data);
}

const cv::Mat& Image::GetUnderlying() const
{
    return m_Impl;
}

void Image::DebugDisplay() const
{
    cv::imshow("Debug Display", m_Impl);
    cv::waitKey();
}

void Image::Release()
{
    m_Impl = cv::Mat{};
}
