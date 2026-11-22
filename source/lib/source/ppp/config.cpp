#include <ppp/config.hpp>

#include <charconv>
#include <ranges>
#include <string>

#include <QFile>
#include <QSettings>

#include <magic_enum/magic_enum.hpp>

#include <ppp/constants.hpp>
#include <ppp/qt_util.hpp>
#include <ppp/util.hpp>
#include <ppp/version.hpp>

#include <ppp/util/log.hpp>

#include <ppp/profile/profile.hpp>

auto GetFirstValidPageSizeIter(const ConfigData& cfg)
{
    if (cfg.m_PageSizes.contains("Letter"))
    {
        return cfg.m_PageSizes.find("Letter");
    }
    if (cfg.m_PageSizes.contains("A4"))
    {
        return cfg.m_PageSizes.find("A4");
    }

    for (auto it{ cfg.m_PageSizes.begin() }; it != cfg.m_PageSizes.end(); ++it)
    {
        const auto& [page_size, info]{ *it };
        if (page_size != Config::c_FitSize && page_size != Config::c_BasePDFSize)
        {
            return it;
        }
    }

    throw std::logic_error{ "No valid page sizes..." };
}
const SizeInfo& ConfigData::GetFirstValidPageSizeInfo() const
{
    return GetFirstValidPageSizeIter(*this)->second;
}
std::string_view ConfigData::GetFirstValidPageSize() const
{
    return GetFirstValidPageSizeIter(*this)->first;
}

auto GetFirstValidCardSizeIter(const ConfigData& cfg)
{
    if (cfg.m_CardSizes.contains("Standard"))
    {
        return cfg.m_CardSizes.find("Standard");
    }

    if (!cfg.m_CardSizes.empty())
    {
        return cfg.m_CardSizes.begin();
    }

    throw std::logic_error{ "No valid card sizes..." };
}
const CardSizeInfo& ConfigData::GetFirstValidCardSizeInfo() const
{
    return GetFirstValidCardSizeIter(*this)->second;
}
std::string_view ConfigData::GetFirstValidCardSize() const
{
    return GetFirstValidCardSizeIter(*this)->first;
}

std::vector<std::string_view> ConfigData::GetAvailableCardSizeNames() const
{
    return m_CardSizes |
           c_CardSizeNames |
           std::ranges::to<std::vector>();
}
std::vector<std::string_view> ConfigData::GetAvailableCardSizeHints() const
{
    return m_CardSizes |
           c_CardSizeHints |
           std::ranges::to<std::vector>();
}

std::vector<std::string_view> ConfigData::GetAvailablePageSizeNames() const
{
    return m_PageSizes |
           c_PageSizeNames |
           std::ranges::to<std::vector>();
}

void Config::Load(const fs::path& config_path,
                  const fs::path& card_svgs_folder)
{
    TRACY_AUTO_SCOPE();

    static_cast<ConfigData&>(*this) = ConfigData{};
    if (!QFile::exists(ToQString(config_path)))
    {
        return;
    }

    QSettings settings(ToQString(config_path), QSettings::IniFormat);
    if (settings.status() == QSettings::Status::NoError)
    {
        {
            settings.beginGroup("DEFAULT");
            if (!settings.value("Config.Version").isValid())
            {
                return;
            }
            settings.endGroup();
        }

        static constexpr auto c_ToStringViews{ std::views::transform(
            [](auto str)
            { return std::string_view(str.data(), str.size()); }) };
        static constexpr auto c_ToFloat{
            [](std::string_view str)
            {
                float val;
#ifdef __clang__
                // Clang and AppleClang do not support std::from_chars overloads with floating points
                val = std::stof(std::string{ str });
#else
                std::from_chars(str.data(), str.data() + str.size(), val);
#endif
                return val;
            },
        };
        static constexpr auto c_GetDecimals{
            [](std::string_view str) -> uint32_t
            {
                auto parts{
                    str |
                    std::views::split('.') |
                    c_ToStringViews |
                    std::ranges::to<std::vector>()
                };
                if (parts.size() != 2)
                {
                    return 0;
                }
                return static_cast<uint32_t>(parts[1].size());
            },
        };

        static constexpr auto c_ParseSize{
            [](std::string str) -> std::optional<SizeInfo>
            {
                std::replace(str.begin(), str.end(), ',', '.');

                const auto parts{
                    str |
                    std::views::split(' ') |
                    c_ToStringViews |
                    std::ranges::to<std::vector>()
                };

                if (parts.size() != 4 || parts[1] != "x")
                {
                    return std::nullopt;
                }

                const auto base_unit_opt{ UnitFromName(parts.back()) };
                if (!base_unit_opt.has_value())
                {
                    return std::nullopt;
                }
                const auto base_unit{ base_unit_opt.value() };
                const auto base_unit_value{ UnitValue(base_unit) };

                const auto width_str{ parts[0] };
                const auto height_str{ parts[2] };

                const auto width{ c_ToFloat(width_str) };
                const auto height{ c_ToFloat(height_str) };

                const auto decimals{ std::max(c_GetDecimals(width_str), c_GetDecimals(height_str)) };

                return SizeInfo{
                    { width * base_unit_value, height * base_unit_value },
                    base_unit,
                    decimals,
                };
            },
        };
        static constexpr auto c_ParseLength{
            [](std::string str) -> std::optional<LengthInfo>
            {
                std::replace(str.begin(), str.end(), ',', '.');

                const auto parts{
                    str |
                    std::views::split(' ') |
                    c_ToStringViews |
                    std::ranges::to<std::vector>()
                };

                if (parts.size() != 2)
                {
                    return std::nullopt;
                }

                const auto base_unit_opt{ UnitFromName(parts.back()) };
                if (!base_unit_opt.has_value())
                {
                    return std::nullopt;
                }
                const auto base_unit{ base_unit_opt.value() };
                const auto base_unit_value{ UnitValue(base_unit) };

                const auto length_str{ parts[0] };
                const auto length{ c_ToFloat(length_str) };

                const auto decimals{ c_GetDecimals(length_str) };

                return LengthInfo{
                    length * base_unit_value,
                    base_unit,
                    decimals,
                };
            },
        };

        {
            settings.beginGroup("DEFAULT");

            m_CheckVersionOnStartup = settings.value("Startup.Version.Check", true).toBool();
            m_ToastTimeoutMS = settings.value("Toast.Duration", 8000).toUInt();

            m_AdvancedMode = settings.value("Advanced.Mode", false).toBool();

            m_NoCropMode = settings.value("No.Crop.Mode", true).toBool();

            {
                const auto fancy_uncrop{ settings.value("Fancy.Uncrop.Mode") };
                if (fancy_uncrop.isValid() && fancy_uncrop.toBool())
                {
                    m_UncropMode = UncropMode::Default;
                }
                else
                {
                    m_UncropMode = magic_enum::enum_cast<UncropMode>(settings.value("Uncrop.Mode", "Mirror").toString().toStdString())
                                       .value_or(UncropMode::Default);
                }
            }

            m_BasePreviewWidth = settings.value("Base.Preview.Width", 248).toInt() * 1_pix;
            m_MaxDPI = settings.value("Max.DPI", 1200).toInt() * 1_dpi;

            {
                const auto card_order{
                    settings.value("Card.Order", "Alphabetical").toString().toStdString()
                };
                const auto card_order_direction{
                    settings.value("Card.Order.Direction", "Ascending").toString().toStdString()
                };
                m_CardOrder = magic_enum::enum_cast<CardOrder>(card_order)
                                  .value_or(CardOrder::Alphabetical);
                m_CardOrderDirection = magic_enum::enum_cast<CardOrderDirection>(card_order_direction)
                                           .value_or(CardOrderDirection::Ascending);
            }

            m_MaxWorkerThreads = settings.value("Max.Worker.Threads", 6).toUInt();
            m_DisplayColumns = settings.value("Display.Columns", 5).toInt();
            m_MaxDisplayColumns = settings.value("Display.Columns.Max", 5).toInt();
            if (settings.contains("Page.Size"))
            {
                m_DefaultPageSize = settings.value("Page.Size", "Letter").toString().toStdString();
            }
            m_ColorCube = settings.value("Color.Cube", "None").toString().toStdString();

            m_VersionOutput = settings.value("Version.Output", false).toBool();

            {
                const auto pdf_backend{ settings.value("PDF.Backend", "PoDoFo").toString().toStdString() };
                SetPdfBackend(magic_enum::enum_cast<PdfBackend>(pdf_backend)
                                  .value_or(PdfBackend::PoDoFo));
            }

            {
                auto pdf_image_format{ settings.value("PDF.Backend.Image.Format") };
                if (pdf_image_format.isValid())
                {
                    if (pdf_image_format.toString() == "Jpg")
                    {
                        m_PdfImageCompression = ImageCompression::Lossy;
                    }
                    else
                    {
                        m_PdfImageCompression = ImageCompression::Lossless;
                    }
                }
                else
                {
                    auto pdf_image_compression{ settings.value("PDF.Backend.Image.Compression", "Lossy")
                                                    .toString()
                                                    .toStdString() };
                    m_PdfImageCompression = magic_enum::enum_cast<ImageCompression>(pdf_image_compression)
                                                .value_or(ImageCompression::Lossy);
                }
            }

            {
                auto png_compression{ settings.value("PDF.Backend.Png.Compression") };
                if (png_compression.isValid())
                {
                    m_PngCompression = std::clamp(png_compression.toInt(), 0, 9);
                }
            }

            {
                auto jpg_quality{ settings.value("PDF.Backend.Jpg.Quality") };
                if (jpg_quality.isValid())
                {
                    m_JpgQuality = std::clamp(jpg_quality.toInt(), 0, 100);
                }
            }

            {
                auto base_unit{ settings.value("Base.Unit") };
                if (base_unit.isValid())
                {
                    m_BaseUnit = UnitFromName(base_unit.toString().toStdString())
                                     .value_or(Unit::Millimeter);
                }
            }

            m_RenderZeroBleedRoundedEdges = settings.value("Content.Creator.Mode", false).toBool();

            settings.endGroup();
        }

        {
            settings.beginGroup("PLUGINS");

            for (const auto& key : settings.allKeys())
            {
                m_PluginsState[key.toStdString()] = true;
            }

            settings.endGroup();
        }

        {
            settings.beginGroup("PAGE_SIZES");

            if (settings.allKeys().size())
            {
                m_PageSizes.clear();
                m_PageSizes[std::string{ Config::c_FitSize }] =
                    Config::g_DefaultPageSizes.at(std::string{ Config::c_FitSize });
                m_PageSizes[std::string{ Config::c_BasePDFSize }] =
                    Config::g_DefaultPageSizes.at(std::string{ Config::c_BasePDFSize });
            }

            for (const auto& key : settings.allKeys())
            {
                if (m_PageSizes.contains(key.toStdString()))
                {
                    continue;
                }

                if (auto info{ c_ParseSize(settings.value(key).toString().toStdString()) })
                {
                    m_PageSizes[key.toStdString()] = std::move(info).value();
                }
            }

            settings.endGroup();
        }

        const auto load_card_size_info{
            [&card_svgs_folder](const QSettings& settings)
            {
                std::optional<CardSizeInfo> full_card_size_info{};
                auto bleed_edge{ settings.value("Input.Bleed") };
                auto card_size{ settings.value("Card.Size") };
                auto corner_radius{ settings.value("Corner.Radius") };
                auto svg_name{ settings.value("Svg.Name") };
                if (bleed_edge.isValid())
                {
                    auto bleed_edge_info{ c_ParseLength(bleed_edge.toString().toStdString()) };
                    if (card_size.isValid() && corner_radius.isValid())
                    {
                        auto card_size_info{ c_ParseSize(card_size.toString().toStdString()) };
                        auto corner_radius_info{ c_ParseLength(corner_radius.toString().toStdString()) };
                        if (bleed_edge_info && card_size_info && corner_radius_info)
                        {
                            full_card_size_info.emplace();
                            full_card_size_info->m_InputBleed = std::move(bleed_edge_info).value();

                            full_card_size_info->m_RoundedRect = {
                                .m_CardSize{ std::move(card_size_info).value() },
                                .m_CornerRadius{ std::move(corner_radius_info).value() },
                            };

                            auto hint{ settings.value("Usage.Hint") };
                            if (hint.isValid())
                            {
                                full_card_size_info->m_Hint = hint.toString().toStdString();
                            }
                        }
                    }
                    else if (svg_name.isValid())
                    {
                        const auto svg_path{ card_svgs_folder / svg_name.toString().toStdString() };
                        if (bleed_edge_info && fs::exists(svg_path))
                        {
                            full_card_size_info.emplace();
                            full_card_size_info->m_InputBleed = std::move(bleed_edge_info).value();

                            full_card_size_info->m_SvgInfo = {
                                .m_SvgName{ svg_name.toString().toStdString() },
                                .m_Svg{ LoadSvg(svg_path) },
                            };
                        }
                    }
                }

                if (full_card_size_info.has_value())
                {
                    full_card_size_info->m_CardSizeScale = std::max(settings.value("Card.Scale", 1.0f).toFloat(), 0.0f);

                    auto hint{ settings.value("Usage.Hint") };
                    if (hint.isValid())
                    {
                        full_card_size_info->m_Hint = hint.toString().toStdString();
                    }
                }

                return full_card_size_info;
            }
        };

        m_CardSizes.clear();
        for (const QString& group : settings.childGroups())
        {
            if (group.startsWith("CARD_SIZE") && group.indexOf("-") != -1)
            {
                settings.beginGroup(group);
                if (auto card_size_info{ load_card_size_info(settings) })
                {
                    const auto group_name_split{ group.split("-") };
                    const QStringList card_size_name_split{ group_name_split.begin() + 1, group_name_split.end() };
                    const auto card_size_name_start{ card_size_name_split.join("-") };
                    auto card_size_name{ card_size_name_start.trimmed().toStdString() };
                    m_CardSizes[std::move(card_size_name)] = std::move(card_size_info).value();
                }
                settings.endGroup();
            }
        }

        if (m_CardSizes.empty())
        {
            m_CardSizes = Config::g_DefaultCardSizes;
        }
    }
}

void Config::Save(const fs::path& config_path) const
{
    TRACY_AUTO_SCOPE();

    QSettings settings(ToQString(config_path), QSettings::IniFormat);
    settings.clear();

    if (settings.status() == QSettings::Status::NoError)
    {
        static constexpr auto c_SetSize{
            [](QSettings& settings, const std::string& name, const SizeInfo& info, float scale = 1.0f)
            {
                const auto& [size, base, decimals]{ info };
                const auto unit{ UnitName(base) };
                const auto unit_value{ UnitValue(base) };
                const auto [width, height]{ (size / unit_value / scale).pod() };
                settings.setValue(name, fmt::format("{0:.{2}f} x {1:.{2}f} {3}", width, height, decimals, unit).c_str());
            }
        };
        static constexpr auto c_SetLength{
            [](QSettings& settings, const std::string& name, const LengthInfo& info, float scale = 1.0f)
            {
                const auto& [length, base, decimals]{ info };
                const auto unit{ UnitName(base) };
                const auto unit_value{ UnitValue(base) };
                settings.setValue(name, fmt::format("{0:.{1}f} {2}", length / unit_value / scale, decimals, unit).c_str());
            }
        };

        {
            settings.beginGroup("DEFAULT");

            settings.setValue("Config.Version", ToQString(ConfigFormatVersion()));

            settings.setValue("Startup.Version.Check", m_CheckVersionOnStartup);
            settings.setValue("Toast.Duration", m_ToastTimeoutMS);

            settings.setValue("Advanced.Mode", m_AdvancedMode);

            settings.setValue("No.Crop.Mode", m_NoCropMode);

            settings.setValue("Uncrop.Mode", ToQString(magic_enum::enum_name(m_UncropMode)));

            settings.setValue("Base.Preview.Width", m_BasePreviewWidth / 1_pix);
            settings.setValue("Max.DPI", m_MaxDPI / 1_dpi);

            const std::string_view card_order{ magic_enum::enum_name(m_CardOrder) };
            const std::string_view card_order_direction{ magic_enum::enum_name(m_CardOrderDirection) };
            settings.setValue("Card.Order", ToQString(card_order));
            settings.setValue("Card.Order.Direction", ToQString(card_order_direction));

            settings.setValue("Max.Worker.Threads", m_MaxWorkerThreads);
            settings.setValue("Display.Columns", m_DisplayColumns);
            settings.setValue("Display.Columns.Max", m_MaxDisplayColumns);
            settings.setValue("Color.Cube", ToQString(m_ColorCube));
            settings.setValue("Version.Output", m_VersionOutput);

            const std::string_view pdf_backend{ magic_enum::enum_name(m_Backend) };
            settings.setValue("PDF.Backend", ToQString(pdf_backend));
            settings.setValue("PDF.Backend.Image.Compression",
                              ToQString(magic_enum::enum_name(m_PdfImageCompression)));

            if (m_PngCompression.has_value())
            {
                settings.setValue("PDF.Backend.Png.Compression", m_PngCompression.value());
            }

            if (m_JpgQuality.has_value())
            {
                settings.setValue("PDF.Backend.Jpg.Quality", m_JpgQuality.value());
            }

            const auto base_unit_name{ UnitName(m_BaseUnit) };
            settings.setValue("Base.Unit", ToQString(base_unit_name));

            settings.setValue("Content.Creator.Mode", m_RenderZeroBleedRoundedEdges);

            settings.endGroup();
        }

        if (std::ranges::contains(m_PluginsState | std::views::values, true))
        {
            settings.beginGroup("PLUGINS");

            for (const auto& [plugin_name, plugin_state] : m_PluginsState)
            {
                if (plugin_state)
                {
                    settings.setValue(ToQString(plugin_name), true);
                }
            }

            settings.endGroup();
        }

        {
            settings.beginGroup("PAGE_SIZES");

            for (const auto& [name, info] : m_PageSizes)
            {
                if (name == Config::c_FitSize || name == Config::c_BasePDFSize)
                {
                    continue;
                }

                c_SetSize(settings, name, info);
            }

            settings.endGroup();
        }

        static constexpr auto c_WriteCardSizeInfo{
            [](QSettings& settings, const CardSizeInfo& card_size_info)
            {
                c_SetLength(settings, "Input.Bleed", card_size_info.m_InputBleed);
                if (static_cast<int32_t>(card_size_info.m_CardSizeScale * 10000) != 10000)
                {
                    settings.setValue("Card.Scale", card_size_info.m_CardSizeScale);
                }
                if (!card_size_info.m_Hint.empty())
                {
                    settings.setValue("Usage.Hint", ToQString(card_size_info.m_Hint));
                }

                if (card_size_info.m_RoundedRect.has_value())
                {
                    c_SetSize(settings, "Card.Size", card_size_info.m_RoundedRect->m_CardSize);
                    c_SetLength(settings, "Corner.Radius", card_size_info.m_RoundedRect->m_CornerRadius);
                }
                else if (card_size_info.m_SvgInfo.has_value())
                {
                    settings.setValue("Svg.Name", ToQString(card_size_info.m_SvgInfo->m_SvgName));
                }
            }
        };

        for (const auto& [card_name, card_size_info] : m_CardSizes)
        {
            settings.beginGroup("CARD_SIZE - " + card_name);
            c_WriteCardSizeInfo(settings, card_size_info);
            settings.endGroup();
        }
    }
    settings.sync();
}

void Config::SetAdvancedMode(bool advanced_mode)
{
    if (m_AdvancedMode != advanced_mode)
    {
        m_AdvancedMode = advanced_mode;
        AdvancedModeChanged(advanced_mode);
    }
}

void Config::SetNoCropMode(bool no_crop_mode)
{
    if (m_NoCropMode != no_crop_mode)
    {
        m_NoCropMode = no_crop_mode;
        NoCropModeChanged(no_crop_mode);
    }
}

void Config::SetSkipEmptyBacksides(bool skip_empty_backsides)
{
    if (m_SkipEmptyBacksides != skip_empty_backsides)
    {
        m_SkipEmptyBacksides = skip_empty_backsides;
        SkipEmptyBacksidesChanged(skip_empty_backsides);
    }
}

void Config::SetCheckVersionOnStartup(bool check_version)
{
    if (m_CheckVersionOnStartup != check_version)
    {
        m_CheckVersionOnStartup = check_version;
        CheckVersionOnStartupChanged(check_version);
    }
}
void Config::SetToastTimeoutMS(uint32_t toast_timeout_ms)
{
    if (m_ToastTimeoutMS != toast_timeout_ms)
    {
        m_ToastTimeoutMS = toast_timeout_ms;
        ToastTimeoutMSChanged(toast_timeout_ms);
    }
}

void Config::SetUncropMode(UncropMode uncrop_mode)
{
    if (m_UncropMode != uncrop_mode)
    {
        m_UncropMode = uncrop_mode;
        UncropModeChanged(uncrop_mode);
    }
}

void Config::SetBasePreviewWidth(Pixel base_preview_width)
{
    if (m_BasePreviewWidth != base_preview_width)
    {
        m_BasePreviewWidth = base_preview_width;
        BasePreviewWidthChanged(base_preview_width);
    }
}
void Config::SetMaxDPI(PixelDensity max_dpi)
{
    if (m_MaxDPI != max_dpi)
    {
        m_MaxDPI = max_dpi;
        MaxDPIChanged(max_dpi);
    }
}

void Config::SetCardOrder(CardOrder card_order)
{
    if (m_CardOrder != card_order)
    {
        m_CardOrder = card_order;
        CardOrderChanged(card_order);
    }
}
void Config::SetCardOrderDirection(CardOrderDirection card_order_direction)
{
    if (m_CardOrderDirection != card_order_direction)
    {
        m_CardOrderDirection = card_order_direction;
        CardOrderDirectionChanged(card_order_direction);
    }
}

void Config::SetMaxWorkerThreads(uint32_t max_worker_threads)
{
    if (m_MaxWorkerThreads != max_worker_threads)
    {
        m_MaxWorkerThreads = max_worker_threads;
        MaxWorkerThreadsChanged(max_worker_threads);
    }
}

void Config::SetDisplayColumns(uint32_t display_columns)
{
    if (m_DisplayColumns != display_columns &&
        display_columns <= m_MaxDisplayColumns)
    {
        m_DisplayColumns = display_columns;
        DisplayColumnsChanged(display_columns);
    }
}
void Config::SetMaxDisplayColumns(uint32_t max_display_columns)
{
    if (m_MaxDisplayColumns != max_display_columns)
    {
        m_MaxDisplayColumns = max_display_columns;
        MaxDisplayColumnsChanged(max_display_columns);

        if (max_display_columns < m_DisplayColumns)
        {
            SetDisplayColumns(max_display_columns);
        }
    }
}

void Config::SetColorCube(std::string_view color_cube)
{
    if (m_ColorCube != color_cube)
    {
        m_ColorCube = color_cube;
        ColorCubeChanged(m_ColorCube);
    }
}

void Config::SetVersionOutput(bool version_output)
{
    if (m_VersionOutput != version_output)
    {
        m_VersionOutput = version_output;
        VersionOutputChanged(version_output);
    }
}

void Config::SetPdfBackend(PdfBackend pdf_backend)
{
    if (m_Backend != pdf_backend)
    {
        m_Backend = pdf_backend;

        if (m_Backend != PdfBackend::PoDoFo)
        {
            m_PageSizes.erase(std::string{ Config::c_BasePDFSize });
        }
        else
        {
            m_PageSizes[std::string{ Config::c_BasePDFSize }] = {};
        }
    }
}
void Config::SetImageCompression(ImageCompression compression)
{
    if (m_PdfImageCompression != compression)
    {
        m_PdfImageCompression = compression;
        ImageCompressionChanged(compression);
    }
}
void Config::SetPngCompression(std::optional<int> png_compression)
{
    if (m_PngCompression != png_compression)
    {
        m_PngCompression = png_compression;
        PngCompressionChanged(png_compression);
    }
}
void Config::SetJpgQuality(std::optional<int> jpg_quality)
{
    if (m_JpgQuality != jpg_quality)
    {
        m_JpgQuality = jpg_quality;
        JpgQualityChanged(jpg_quality);
    }
}

void Config::SetBaseUnit(Unit base_unit)
{
    if (m_BaseUnit != base_unit)
    {
        m_BaseUnit = base_unit;
        BaseUnitChanged(base_unit);
    }
}

void Config::EnablePlugin(std::string plugin_name)
{
    const auto it{ m_PluginsState.find(plugin_name) };
    if (it == m_PluginsState.end())
    {
        auto [insert_it, _]{
            m_PluginsState
                .emplace(std::pair{ std::move(plugin_name), true })
        };
        PluginEnabled(insert_it->first);
    }
    else if (it->second != true)
    {
        it->second = true;
        PluginEnabled(it->first);
    }
}
void Config::DisablePlugin(std::string plugin_name)
{
    const auto it{ m_PluginsState.find(plugin_name) };
    if (it != m_PluginsState.end() && it->second)
    {
        it->second = false;
        PluginDisabled(it->first);
    }
}

bool Config::SvgCardSizeAdded(const fs::path& svg_path,
                              LengthInfo input_bleed)
{
    TRACY_AUTO_SCOPE();

    if (!fs::exists(svg_path))
    {
        return false;
    }

    m_CardSizes[svg_path.stem().string()] = CardSizeInfo{
        .m_InputBleed{ input_bleed },
        .m_Hint{},
        .m_CardSizeScale = 1.0f,

        .m_RoundedRect{ std::nullopt },

        .m_SvgInfo{ {
            .m_SvgName{ svg_path.filename().string() },
            .m_Svg{ LoadSvg(svg_path) },
        } }
    };

    return true;
}

void Config::SetAvailableCardSizes(CardSizes card_sizes)
{
    if (card_sizes.empty())
    {
        LogError("Attempting to remove all card sizes. Ignoring request.");
        return;
    }

    m_CardSizes = std::move(card_sizes);
    AvailableCardSizesChanged(m_CardSizes);
}
void Config::SetAvailablePageSizes(PageSizes page_sizes)
{
    if (page_sizes.empty())
    {
        LogError("Attempting to remove all page sizes. Ignoring request.");
        return;
    }

    m_PageSizes = std::move(page_sizes);
    AvailablePageSizesChanged(m_PageSizes);
}
