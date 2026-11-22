#pragma once

#include <mutex>
#include <string>

#include <QByteArray>

#include <ppp/util.hpp>

#include <ppp/config_types.hpp>
#include <ppp/project/card_info.hpp>

#include <ppp/profile/profile.hpp>

struct ImageParameters
{
    PixelDensity m_DPI{ 0_dpi };
    Pixel m_Width{ 0_pix };
    Size m_CardSize{ 0_mm, 0_mm };
    Length m_FullBleedEdge{ 0_mm };
    std::string m_ColorCube{ "" };
    Rotation m_Rotation{ Rotation::None };
    BleedType m_BleedType{ BleedType::Default };
    BadAspectRatioHandling m_BadAspectRatioHandling{ BadAspectRatioHandling::Default };
    UncropMode m_UncropMode{ UncropMode::Default };
    bool m_WillWriteOutput{ true };
};

struct ImageDataBaseEntry
{
    QByteArray m_SourceHash;
    ImageParameters m_Params;
};

class ImageDataBase
{
  public:
    static ImageDataBase FromFile(const fs::path& path);

    ImageDataBase& Read(const fs::path& path);
    void Write();

    // Checks if the given file is part of the database at all, indicating that
    // we previously touched this file
    bool FindEntry(const fs::path& destination) const;

    // Tests if the mapping exists in the database and returns:
    //  - an empty hash if matches
    //  - the source hash if it mismatches
    // Note: Assumes source exists, if it doesn't an empty hash will be returned
    QByteArray TestEntry(const fs::path& destination, const fs::path& source, ImageParameters params) const;

    // Puts the given mapping into the database
    void PutEntry(const fs::path& destination, QByteArray source_hash, ImageParameters params);

  private:
    using DataBaseMap = std::unordered_map<fs::path, ImageDataBaseEntry>;

    ImageDataBase(fs::path path);
    ImageDataBase(DataBaseMap database,
                  fs::path path);

    mutable TRACY_DECLARE_MUTEX(std::mutex, m_Mutex);
    DataBaseMap m_DataBase;

    fs::path m_Path;
};
