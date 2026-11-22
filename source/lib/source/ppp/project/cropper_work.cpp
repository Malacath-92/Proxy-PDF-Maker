#include <ppp/project/cropper_work.hpp>

#include <QEventLoop>
#include <QThreadPool>
#include <QTimer>

#include <ppp/profile/profile.hpp>

#include <ppp/project/image_database.hpp>
#include <ppp/project/image_ops.hpp>

static ProjectData CopyRelevant(const ProjectData& data, const Config& config, bool backside)
{
    TRACY_AUTO_SCOPE();
    ProjectData copy_data{ config };
    copy_data.m_ImageDir = data.m_ImageDir;
    copy_data.m_CropDir = data.m_CropDir;
    copy_data.m_UncropDir = data.m_UncropDir;
    copy_data.m_ImageCache = data.m_ImageCache;
    copy_data.m_BleedEdge =
        backside
            ? data.m_BleedEdge + data.m_EnvelopeBleedEdge + data.m_BacksideExtraBleedEdge
            : data.m_BleedEdge + data.m_EnvelopeBleedEdge;
    copy_data.m_CardSizeChoice = data.m_CardSizeChoice;
    return copy_data;
}

static ConfigData CopyRelevant(const Config& config)
{
    TRACY_AUTO_SCOPE();
    return ConfigData{
        .m_NoCropMode = config.m_NoCropMode,
        .m_UncropMode = config.m_UncropMode,
        .m_BasePreviewWidth{ config.m_BasePreviewWidth },
        .m_MaxDPI{ config.m_MaxDPI },
        .m_ColorCube{ config.m_ColorCube },
        .m_RenderZeroBleedRoundedEdges = config.m_RenderZeroBleedRoundedEdges,
        .m_CardSizes{ config.m_CardSizes },
    };
}

static Image FixImageAspectRatio(Image source_image,
                                 BadAspectRatioHandling ratio_handling,
                                 float target_aspect_ratio)
{
    TRACY_AUTO_SCOPE();

    static constexpr float c_IgnoreThreshold{ 0.01f };
    const float aspect_ratio{ source_image.AspectRatio() };
    if (ratio_handling == BadAspectRatioHandling::Ignore ||
        std::abs(aspect_ratio - target_aspect_ratio) < c_IgnoreThreshold)
    {
        return source_image;
    }

    const Pixel width{ source_image.Width() };
    const Pixel height{ source_image.Height() };

    switch (ratio_handling)
    {
    case BadAspectRatioHandling::Ignore:
        std::unreachable();
    case BadAspectRatioHandling::Expand:
        if (aspect_ratio < target_aspect_ratio)
        {
            const Pixel target_width{ height * target_aspect_ratio };
            const auto width_diff{ target_width - width };
            const auto width_diff_half{ dla::math::round(width_diff / 2) };
            return source_image.AddReflectBorder(
                dla::math::floor(width_diff_half),
                0_pix,
                dla::math::floor(width_diff_half),
                0_pix);
        }
        else
        {
            const Pixel target_height{ width / target_aspect_ratio };
            const auto height_diff{ target_height - height };
            const auto height_diff_half{ height_diff / 2 };
            return source_image.AddReflectBorder(
                0_pix,
                dla::math::floor(height_diff_half),
                0_pix,
                dla::math::ceil(height_diff_half));
        }
    case BadAspectRatioHandling::Stretch:
    {
        const Pixel target_width{
            aspect_ratio > target_aspect_ratio
                ? width
                : height * target_aspect_ratio
        };
        const Pixel target_height{
            aspect_ratio < target_aspect_ratio
                ? height
                : width / target_aspect_ratio
        };
        return source_image.Resize({
            target_width,
            target_height,
        });
    }
    case BadAspectRatioHandling::Crop:
        if (aspect_ratio > target_aspect_ratio)
        {
            const Pixel target_width{ height * target_aspect_ratio };
            const auto width_diff{ width - target_width };
            const auto width_diff_half{ dla::math::round(width_diff / 2) };
            return source_image.Crop(
                dla::math::floor(width_diff_half),
                0_pix,
                dla::math::floor(width_diff_half),
                0_pix);
        }
        else
        {
            const Pixel target_height{ width / target_aspect_ratio };
            const auto height_diff{ height - target_height };
            const auto height_diff_half{ height_diff / 2 };
            return source_image.Crop(
                0_pix,
                dla::math::floor(height_diff_half),
                0_pix,
                dla::math::ceil(height_diff_half));
        }
    }

    std::unreachable();
}

CropperWork::CropperWork(std::atomic_uint32_t& alive_cropper_work)
    : m_AliveCropperWork{ alive_cropper_work }
{
    m_AliveCropperWork.fetch_add(1, std::memory_order_release);

    setAutoDelete(false);
}

CropperWork::~CropperWork()
{
    m_AliveCropperWork.fetch_sub(1, std::memory_order_release);
}

void CropperWork::Start()
{
    QThreadPool::globalInstance()->start(this, m_Priorty);
}

void CropperWork::Restart()
{
    if (!m_CancelRequested.load(std::memory_order_relaxed))
    {
        m_State.store(State::Waiting);
        Finished(Conclusion::RestartRequested);
    }
    else
    {
        Finished(Conclusion::Cancelled);
    }
}

void CropperWork::Cancel()
{
    State expected{ State::Waiting };
    m_State.compare_exchange_strong(expected, State::Cancelled);

    m_CancelRequested.store(true, std::memory_order_relaxed);
}

int CropperWork::Priority() const
{
    return m_Priorty;
}

void CropperWork::Block()
{
    State expected{ State::Waiting };
    m_State.compare_exchange_strong(expected, State::Blocked);
}
void CropperWork::Unblock()
{
    State expected{ State::Blocked };
    if (m_State.compare_exchange_strong(expected, State::Waiting))
    {
        OnUnblocked(QPrivateSignal{});
    }
}

void CropperWork::Delay()
{
    State expected{ State::Waiting };
    m_State.compare_exchange_strong(expected, State::Delayed);
}

bool CropperWork::EnterRun()
{
    const auto state{ m_State.load(std::memory_order_acquire) };
    if (state == State::Cancelled)
    {
        Finished(Conclusion::Cancelled);
        return false;
    }

    if (state == State::Delayed)
    {
        return false;
    }

    if (state == State::Blocked)
    {
        QEventLoop loop;
        QObject::connect(this, &CropperWork::OnUnblocked, &loop, &QEventLoop::quit);
        loop.exec();
    }

    m_State.store(State::Running, std::memory_order_relaxed);
    return true;
}

bool CropperWork::ImageHasBleed(const fs::path& image_path,
                                Rotation rotation,
                                float card_with_full_bleed_aspect_ratio,
                                float card_aspect_ratio,
                                BleedType forced_type)
{
    switch (forced_type)
    {
    case BleedType::Infer:
    {
        const auto source_image_meta{ Image::ReadMetaData(image_path).Rotate(rotation) };

        const auto image_aspect_ratio{ source_image_meta.AspectRatio() };
        const auto with_bleed_diff{
            std::abs(image_aspect_ratio - card_with_full_bleed_aspect_ratio)
        };
        const auto without_bleed_diff{
            std::abs(image_aspect_ratio - card_aspect_ratio)
        };
        return with_bleed_diff < without_bleed_diff;
    }
    case BleedType::FullBleed:
        return true;
    case BleedType::NoBleed:
        return false;
    }
    std::unreachable();
}

CropperCropWork::CropperCropWork(
    std::atomic_uint32_t& alive_cropper_work,
    std::atomic_uint32_t& running_crop_work,
    fs::path card_name,
    fs::path image_path,
    bool backside_bleed,
    std::function<const cv::Mat*(std::string_view)> get_color_cube,
    ImageDataBase& image_db,
    const Project& project,
    const Config& config)
    : CropperWork{ alive_cropper_work }
    , m_RunningCropperWork{ running_crop_work }
    , m_CardName{ std::move(card_name) }
    , m_ImagePath{ std::move(image_path) }
    , m_Rotation{ project.GetCardRotation(m_CardName) }
    , m_BleedType{ project.GetCardBleedType(m_CardName) }
    , m_BadAspectRatioHandling{ project.GetCardBadAspectRatioHandling(m_CardName) }
    , m_GetColorCube{ get_color_cube }
    , m_ImageDB{ image_db }
    , m_Data{ CopyRelevant(project.m_Data, config, backside_bleed) }
    , m_Cfg{ CopyRelevant(config) }
{
}

void CropperCropWork::run()
{
    if (!EnterRun())
    {
        return;
    }

    m_RunningCropperWork.fetch_add(1, std::memory_order_release);
    AtScopeExit decrement_work_counter{
        // Capture the atomic as a pointer, since we may call this after the
        // work object has been destroyed
        [running_crop_work = &m_RunningCropperWork]() mutable
        {
            running_crop_work->fetch_sub(1, std::memory_order_release);
        }
    };

    try
    {
        TRACY_AUTO_SCOPE();
        TRACY_SCOPE_NAME(CropperCropWork::run);
        TRACY_SCOPE_COLOR(0x880088);

        const Length bleed_edge{ m_Data.m_BleedEdge };
        const PixelDensity max_density{ m_Cfg.m_MaxDPI };

        const auto full_bleed_edge{ m_Data.CardFullBleed(m_Cfg) };
        const auto card_size{ m_Data.CardSize(m_Cfg) };
        const auto card_size_with_bleed{ m_Data.CardSizeWithBleed(m_Cfg) };
        const auto card_size_with_full_bleed{ m_Data.CardSizeWithFullBleed(m_Cfg) };

        const fs::path output_dir{ m_Data.GetOutputFolder(m_Cfg) };

        const fs::path input_file{ m_ImagePath };
        const fs::path crop_dir{ m_Data.m_CropDir };
        const fs::path uncrop_dir{ m_Data.m_UncropDir };

        const fs::path crop_file{ crop_dir / m_CardName };
        const fs::path output_file{ output_dir / m_CardName };

        const auto card_aspect_ratio{ card_size.x / card_size.y };
        const auto card_with_full_bleed_aspect_ratio{
            card_size_with_full_bleed.x / card_size_with_full_bleed.y
        };

        const std::string color_cube_name{ m_Cfg.m_ColorCube };
        const bool do_color_correction{ color_cube_name != "None" };
        const cv::Mat* color_cube{ do_color_correction ? m_GetColorCube(color_cube_name) : nullptr };

        const ImageParameters image_params{
            .m_DPI{ max_density },
            .m_CardSize{ card_size },
            .m_FullBleedEdge{ full_bleed_edge },
            // No need to set m_ColorCube here, it's already implied by the out path
            .m_Rotation = m_Rotation,
            .m_BleedType = m_BleedType,
            .m_BadAspectRatioHandling = m_BadAspectRatioHandling,
        };

        QByteArray input_file_hash{
            m_ImageDB.TestEntry(output_file, input_file, image_params)
        };

        // empty hash indicates that the source has not changed
        if (input_file_hash.isEmpty())
        {
            Finished(Conclusion::Skipped);
            return;
        }

        class LazyReadImage : public Image
        {
          public:
            LazyReadImage(const fs::path& path,
                          Rotation rotation)
                : m_Path{ path }
                , m_Rotation{ rotation }
            {
            }

            LazyReadImage& operator=(Image&& rhs)
            {
                *static_cast<Image*>(this) = std::move(rhs);
                return *this;
            }

            void DoRead()
            {
                if (!Valid())
                {
                    *this = Image::Read(m_Path)
                                .Rotate(m_Rotation);
                }
            }

          private:
            const fs::path& m_Path;
            Rotation m_Rotation;
        };

        LazyReadImage source_image{ input_file, m_Rotation };
        const bool image_has_bleed{ ImageHasBleed(input_file,
                                                  m_Rotation,
                                                  card_with_full_bleed_aspect_ratio,
                                                  card_aspect_ratio,
                                                  m_BleedType) };
        const bool image_is_precropped{ !image_has_bleed };

        if (image_is_precropped)
        {
            const auto uncropped_file_path{ uncrop_dir / m_CardName };

            const ImageParameters uncrop_image_params{
                .m_DPI{ image_params.m_DPI },
                .m_CardSize{ image_params.m_CardSize },
                .m_FullBleedEdge{ image_params.m_FullBleedEdge },
                .m_Rotation = image_params.m_Rotation,
                .m_BleedType = image_params.m_BleedType,
                .m_BadAspectRatioHandling = image_params.m_BadAspectRatioHandling,
                .m_UncropMode = m_Cfg.m_UncropMode,
            };

            QByteArray uncrop_input_file_hash{
                m_ImageDB.TestEntry(uncropped_file_path, input_file, uncrop_image_params)
            };

            // empty hash indicates that the source has not changed
            if (uncrop_input_file_hash.isEmpty())
            {
                if (m_Cfg.m_NoCropMode)
                {
                    Finished(Conclusion::Skipped);
                    return;
                }

                // load the uncropped file
                source_image = Image::Read(uncropped_file_path);
            }
            else
            {
                // do the uncrop, write the file, and copy to source_image
                source_image.DoRead();
                source_image = FixImageAspectRatio(source_image,
                                                   m_BadAspectRatioHandling,
                                                   card_aspect_ratio);
                Image uncropped_image{ UncropImage(source_image,
                                                   m_CardName,
                                                   card_size,
                                                   full_bleed_edge,
                                                   m_Cfg.m_UncropMode) };
                uncropped_image.Write(uncropped_file_path, 3, 100, card_size_with_full_bleed);
                m_ImageDB.PutEntry(uncropped_file_path, std::move(uncrop_input_file_hash), image_params);

                if (m_Cfg.m_NoCropMode)
                {
                    Finished(Conclusion::Success);
                    return;
                }
                source_image = std::move(uncropped_image);
            }
        }
        else
        {
            if (m_Cfg.m_NoCropMode)
            {
                Finished(Conclusion::Skipped);
                return;
            }

            source_image.DoRead();
            source_image = FixImageAspectRatio(source_image,
                                               m_BadAspectRatioHandling,
                                               card_with_full_bleed_aspect_ratio);
        }

        assert(source_image.Valid());

        const Image cropped_image{
            CropImage(source_image,
                      m_CardName,
                      card_size,
                      full_bleed_edge,
                      bleed_edge,
                      max_density)
        };
        if (do_color_correction)
        {
            const Image vibrant_image{ cropped_image.ApplyColorCube(*color_cube) };
            vibrant_image.Write(output_file, 3, 100, card_size_with_bleed);
        }
        else
        {
            cropped_image.Write(output_file, 3, 100, card_size_with_bleed);
        }

        if (m_Cfg.m_RenderZeroBleedRoundedEdges)
        {
            const auto corner_radius{ m_Data.CardCornerRadius(m_Cfg) };

            const Image no_bleed_image{
                CropImage(source_image,
                          m_CardName,
                          card_size,
                          full_bleed_edge,
                          0_mm,
                          max_density)
            };
            const Image rounded_corners_image{
                no_bleed_image.RoundCorners(card_size, corner_radius)
            };

            const auto rounded_output_file{
                fs::path{ crop_file }
                    .replace_filename(crop_file.stem().string() +
                                      "_rounded.png")
            };
            rounded_corners_image.Write(rounded_output_file, 3, 100, card_size);
        }

        // If there are any early-exists we need to move this into a RAII wrapper
        m_ImageDB.PutEntry(output_file, std::move(input_file_hash), image_params);

        Finished(Conclusion::Success);
    }
    catch (...)
    {
        TRACY_AUTO_SCOPE();

        if (m_Retries.load(std::memory_order_relaxed) < c_MaxRetries)
        {
            // If user updated the file we may be reading it's still being written to,
            // Hopefully that's the only reason to end up here...
            m_Retries.fetch_add(1, std::memory_order_relaxed);
            Restart();
        }
        else
        {
            Finished(Conclusion::Failure);
        }
    }
}

CropperPreviewWork::CropperPreviewWork(
    std::atomic_uint32_t& alive_cropper_work,
    fs::path card_name,
    fs::path image_path,
    bool force,
    std::function<const cv::Mat*(std::string_view)> get_color_cube,
    ImageDataBase& image_db,
    const Project& project,
    const Config& config)
    : CropperWork{ alive_cropper_work }
    , m_CardName{ std::move(card_name) }
    , m_ImagePath{ std::move(image_path) }
    , m_Rotation{ project.GetCardRotation(m_CardName) }
    , m_BleedType{ project.GetCardBleedType(m_CardName) }
    , m_BadAspectRatioHandling{ project.GetCardBadAspectRatioHandling(m_CardName) }
    , m_Force{ force }
    , m_GetColorCube{ std::move(get_color_cube) }
    , m_ImageDB{ image_db }
    , m_Data{ CopyRelevant(project.m_Data, config, false) }
    , m_Cfg{ CopyRelevant(config) }
{
    m_Priorty = 1;
}

void CropperPreviewWork::run()
{
    if (!EnterRun())
    {
        return;
    }

    try
    {
        TRACY_AUTO_SCOPE();
        TRACY_SCOPE_NAME(CropperPreviewWork::run);
        TRACY_SCOPE_COLOR(0x008888);

        const Pixel preview_width{ m_Cfg.m_BasePreviewWidth };
        const PixelSize uncropped_size{ preview_width, dla::math::round(preview_width / m_Data.CardRatio(m_Cfg)) };
        const auto full_bleed_edge{ m_Data.CardFullBleed(m_Cfg) };
        const Size card_size{ m_Data.CardSize(m_Cfg) };
        const Size card_size_with_full_bleed{ m_Data.CardSizeWithFullBleed(m_Cfg) };

        const fs::path input_file{ m_ImagePath };

        const auto card_aspect_ratio{ card_size.x / card_size.y };
        const auto card_with_full_bleed_aspect_ratio{
            card_size_with_full_bleed.x / card_size_with_full_bleed.y
        };

        const std::string color_cube_name{ m_Cfg.m_ColorCube };
        const bool do_color_correction{ color_cube_name != "None" };
        const cv::Mat* color_cube{ do_color_correction ? m_GetColorCube(color_cube_name) : nullptr };

        const fs::path output_file{ fs::path{ input_file }.replace_extension(".prev") };

        {
            // ... and generate Preview ...
            if (fs::exists(input_file))
            {
                const bool image_has_bleed{ ImageHasBleed(input_file,
                                                          m_Rotation,
                                                          card_with_full_bleed_aspect_ratio,
                                                          card_aspect_ratio,
                                                          m_BleedType) };

                // Fake image parameters
                const ImageParameters image_params{
                    .m_Width{ preview_width },
                    .m_CardSize{ card_size },
                    .m_FullBleedEdge{ full_bleed_edge },
                    .m_ColorCube{ color_cube_name },
                    .m_Rotation = m_Rotation,
                    .m_BleedType = m_BleedType,
                    .m_BadAspectRatioHandling = m_BadAspectRatioHandling,
                    .m_UncropMode = image_has_bleed ? UncropMode::Default
                                                    : m_Cfg.m_UncropMode,
                    .m_WillWriteOutput = false,
                };

                QByteArray input_file_hash{
                    m_ImageDB.TestEntry(output_file, input_file, image_params)
                };

                // empty hash indicates that the source has not changed
                if (input_file_hash.isEmpty() && !m_Force)
                {
                    Finished(Conclusion::Skipped);
                    return;
                }

                const Image source_image{
                    [&]()
                    {
                        if (do_color_correction)
                        {
                            return Image::Read(input_file)
                                .Rotate(m_Rotation)
                                .ApplyColorCube(*color_cube);
                        }
                        else
                        {
                            return Image::Read(input_file)
                                .Rotate(m_Rotation);
                        }
                    }()
                };

                static constexpr auto c_BadAspectRatioTolerance{
                    0.01f
                };
                static constexpr auto c_BadRotationTolerance{
                    0.01f
                };

                const auto image_aspect_ratio{ source_image.AspectRatio() };

                const bool bad_rotation{
                    std::abs(image_aspect_ratio - 1.0f / card_aspect_ratio) < c_BadRotationTolerance ||
                    std::abs(image_aspect_ratio - 1.0f / card_with_full_bleed_aspect_ratio) < c_BadRotationTolerance
                };

                auto image_preview{ new ImagePreview };
                if (image_has_bleed)
                {
                    const Image image{
                        FixImageAspectRatio(source_image,
                                            m_BadAspectRatioHandling,
                                            card_with_full_bleed_aspect_ratio)
                            .Resize(uncropped_size)
                    };

                    const auto with_bleed_diff{
                        std::abs(image_aspect_ratio - card_with_full_bleed_aspect_ratio)
                    };
                    const bool bad_aspect_ratio{
                        with_bleed_diff > c_BadAspectRatioTolerance
                    };
                    const bool bad_aspect_ratio_ignored{
                        m_BadAspectRatioHandling == BadAspectRatioHandling::Ignore
                    };

                    image_preview->m_UncroppedImage = image;
                    image_preview->m_CroppedImage = CropImage(image, m_CardName, card_size, full_bleed_edge, 0_mm, 1200_dpi);
                    image_preview->m_BadAspectRatio = bad_aspect_ratio && bad_aspect_ratio_ignored;
                    image_preview->m_BadRotation = bad_rotation;
                }
                else
                {
                    const PixelSize cropped_size{
                        [&]() -> PixelSize
                        {
                            const auto [w, h]{ uncropped_size.pod() };
                            const auto [bw, bh]{ card_size_with_full_bleed.pod() };
                            const auto density{ dla::math::min(w / bw, h / bh) };
                            const auto crop{ dla::math::round(full_bleed_edge * density) };
                            return uncropped_size - 2.0f * crop;
                        }()
                    };

                    const Image image{
                        FixImageAspectRatio(source_image,
                                            m_BadAspectRatioHandling,
                                            card_aspect_ratio)
                            .Resize(cropped_size)
                    };

                    const auto without_bleed_diff{
                        std::abs(image_aspect_ratio - card_aspect_ratio)
                    };
                    const bool bad_aspect_ratio{
                        without_bleed_diff > c_BadAspectRatioTolerance
                    };
                    const bool bad_aspect_ratio_ignored{
                        m_BadAspectRatioHandling == BadAspectRatioHandling::Ignore
                    };

                    image_preview->m_CroppedImage = image;
                    image_preview->m_UncroppedImage = UncropImage(image,
                                                                  m_CardName,
                                                                  card_size,
                                                                  full_bleed_edge,
                                                                  m_Cfg.m_UncropMode);
                    image_preview->m_BadAspectRatio = bad_aspect_ratio && bad_aspect_ratio_ignored;
                    image_preview->m_BadRotation = bad_rotation;
                }

                m_ImageDB.PutEntry(output_file, std::move(input_file_hash), image_params);

                PreviewUpdated(m_CardName, image_preview, m_Rotation);
            }
        }

        Finished(Conclusion::Success);
    }
    catch (...)
    {
        TRACY_AUTO_SCOPE();

        if (m_Retries.load(std::memory_order_relaxed) < c_MaxRetries)
        {
            // If user updated the file we may be reading it's still being written to,
            // Hopefully that's the only reason to end up here...
            m_Retries.fetch_add(1, std::memory_order_relaxed);
            Restart();
        }
        else
        {
            Finished(Conclusion::Failure);
        }
    }
}
