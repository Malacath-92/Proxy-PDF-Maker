# Changelog
All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

## [2.2.3] - 2026-11-22

### Added
- New "Bleed Extension" option that determines how cards that are missing a bleed edge are extended.

### Fixed
- Separate backside pdf is output to the same folder as the frontside pdf now.

## [2.2.2] - 2026-11-11

### Fixed
- Updated an internal library that had a vulnerability.

## [2.2.1] - 2026-07-14

### Fixed
- When sorting cards by their backside there is no longer the chance that the hidden flag of backsides gets messed up. It may still be messed up for existing projects.
- The preview now refreshes when it is open while changing the `Skip Empty Backsides` setting.
- When changing the default backside it should now hide/unhide that card correctly.
- After having a backside automatically matched to its frontside we no longer keep that flag permanently, which would prevent the user from changing the backside to some other choice.
- Fixed a visual bug on Windows where the frontside of a stacked view would be hidden while hovering the backside.

## [2.2.0] - 2026-07-13

### Added
- Under `Global Config` an option to `Skip Empty Backsides` was added, which does what it says and nothing more.

### Fixed
- Reduce the chance for crashes when the project loads images in an unexpected order.
- The guides will be visible on the preview on backsides only when the corresponding option is enabled.

## [2.1.3] - 2026-07-13

### Fixed
- When the user loads a project which points to an image folder that can not be created the app will no longer crash.
- Setting the current guides colors as default now works as expected instead of always falling back to pure black.

## [2.1.2] - 2026-07-10

### Fixed
- The app will no longer crash when reading a corrupted image cache, but will just discard it instead.
- A card's backside tooltip will now display correctly.
- The app will no longer crash when the user closes the downloader window too eagerly after a download finishes.

## [2.1.1] - 2026-01-10

### Fixed
- Creating a new project with a completely empty image folder will no longer crash.

## [2.1.0] - 2026-30-09

### Added
- Under `Card Options` there is now a `Inline Backsides` option which will place backsides of cards right next to the card.

### Fixed
- Cards will no longer stretch in the card area when enabling/disabling backsides.
- When loading a project the cards will now be directly sorted in the same order they were saved in.

## [2.0.1] - 2026-29-09

### Fixed
- Fix a crash during downloading images if those images are new to the project.

## [2.0.0] - 2026-25-09

### Added
- In the `F1` popup there is a new button added that automatically zips up the current project and all config to make it easier to report a bug.
- When encountering a crash the app will now try to log a callstack before shutting down, which hopefully make it easier to diagnose crashes.
- When rendering a project that contains image with warnings the user will now be notified of that and is given the option to cancel.
- A new advanced option named `Underlay PDF` was added, which put a given base PDF on top of the empty page before rendering cards on top. This is sisimilarmilar to `Base PDF` but you don't lose control over the size of the page.
- The `MtG Card Downloader` plugin now also accepts a Scyfall decklist in the `.json` format.
- The current base PDF will now be visible in the preview.
- An approximation of a page header is shown in the preview.
- The project is now written into the pdf as metadata, this allows recovering it from old rendered pdfs if it gets lost.

### Changed
- Projects, resources, logs, and config files are now stored in standard folders as opposed to next to the app. This affects only the GUI app, not the CLI. On first startup you will be prompted to migrate all that data, just press yes and move on with your life.
- The actions buttons (`Open Images`, `Set Image Folder`, `Render PDF`) have been moved to the corner of the main card area so they are always visible without taking space from the options.
- The `New Project` button will now open a popup where you can pick a few core options for the new project, everything else will be reset to default (respecting user-selected defaults).
- The `MtG Card Downloader` plugin is sped up significantly with both Scryfall and MPCFill as a source.
- The cropper threads should be significantly faster now when they don't have work to do.
- Loading a project now uses a drop-down instead of opening a file browser.
- The auto-update flow now includes more progress-updates via toast notifications.

### Fixed
- All known cases where custom card shapes would not correctly be clipped have been fixed.
- The card preview now shows a white page in all themes.
- Resetting an option that is defined by a nested value (such as spacing) will no longer result in a crash.
- It is no longer possible to increase the amount of display columns so much that a maximized window will be forced to resize.
- The `MtG Card Downloader` plugin now works again with both Scryfall and MPCFill as a source.
- The `MtG Card Downloader` will no longer crash when being given an MPCFill xml file with gaps.
- PDF files now correctly declare their color space to be sRGB, which fixes display issues on screens with a non-sRGB color space.
- The `MtG Card Downloader` plugin will no longer deadlock when the cropper is still working as the plugin is opened.
- While running the Nightly build, on startup when checking for an update, the app will only check if there is a newer Nightly build, ignoring any stable releases. 
- On first startup, the app will no longer error from not having a project to open.
- There will no longer be a crash on shutdown when there are still previews being generated.

### Removed
- All styles other than `Default`, and `Fusion` were removed and replaced with several `Breeze` styles. This lets you pick a dark theme irrespective of the system's theme.

## [1.9.0] - 2026-10-07

### Added
- Auto-Update functionality is now available, either from the update toast message or via the cli with `--update`.
- Another option for fixing bad aspect ratio is available that will just crop the image to make the aspect ratio fit.

### Changed
- When the project fails loading on startup the user will be informed via a toast notification and the corrupt project file is backed up.

## [1.8.0] - 2026-07-07

### Added
- A button in the card grid that lets you modify the amount of each card in a decklist format, featuring full auto-complete features.

### Changed
- In `No Crop Mode` the rounded corner option now uses only clipping paths, speeding up pdf generation in that case.

### Fixed
- Rounded corner option works in `No Crop Mode` again.
- `No Crop Mode` and `Render to PNG` now function together as expected.
- Image files downloaded from Scryfall from a query now have a name matching cards downloaded via a decklist.

## [1.7.1] - 2026-22-05

### Fixed
- Cards are now properly rotated when rendering out a png file.

## [1.7.0] - 2026-13-05

### Added
- A new `Upscale` option has been added to the MtG Card Downloader.
- You can now sort cards by their backside with the `Card Order` option.
- YuGiOh decks can now be downloaded via a new YuGiOh Card Downloader plugin.
- Current relevant settings are now printed on the alignment page.

### Changed
- When disabling backside downloads in the MtG Card Downloader, the existing default backside will no longer be reset or deleted.
- Images are no longer cropped, but inserted with a clipping mast into pdf files. This should significantly speed up the full workflow. This behavior can be reverted via the `No Crop Mode` under `Global Config`.
- The onboarding instructions (seen when no cards are part of the project) now also points towards the plugins.
- In the plugins popup, some info has been added to guide users to how to actually use a plugin once enabled.

### Fixed
- Adjusted the MtG Card Downloader to the new Scryfall rate-limits.
- When dropping an image onto the window, the image will be added properly now even if the path contains unusual characters.
- Some hardcoded mentions of bleed edge no longer cause generation of bad previews with some card sizes.
- DPI capping code will no longer incorrectly cap in some corner cases.

## [1.6.1] - 2026-03-04

### Added
- A new option `Version Output` under `Global Config` is available that avoids overriding existing pdfs but instead writes as a new version.

### Changed
- Exported `.svg` and `.dxf` files no longer contain the outer-most edge that envelopes all cards, since the exported files contain correct dimensions anyways.

### Fixed
- When changing bleed while having rotated cards visible in the preview, those cards will no longer rotate to default.
- The `Guides Offset` setting now affects the preview correctly.

## [1.6.0] - 2026-11-03

### Added
- Individual cards can now have a clear backside selected, either via their context menu or via the `Clear` button in the image browser.
- The default backside can be set to clear as well via the `Clear` button in the image browser.
- In the print preview all cards have had a `Skip this Slot` option added to their context menu, which allows skipping the chosen slot in the layout. This setting also affects generated `.svg` and `.dxf` files.
- By dropping `.svg` files onto the app you can add a custom card size that has exactly the shape defined by the `.svg` file. This shape also affects generated `.svg` and `.dxf` files.
- A new option `Check for Updates` is available under `Global Config` that allows you to disable the update check.
- A new option `Toast Duration` is available under `Global Config` lets you change how long the toast notifications are on-screen, or disable them completely by setting the duration to 0 seconds.
- Under `Card Options` there is a new option `Backside Extra Bleed` available that allows adding extra bleed to the backside only, useful when preparing prints for die cutting by combining it with spacing.

### Changed
- The image browser has had a `Reset` button added, which can be used as an alternative to the context menu for resetting individual card backs to the default.
- The threading model of the pdf generation was changed, such that it now pre-caches all images in the pdf-document and then generates the pages. This reduced the occurence of some rare edge cases seen on slow machines that resulted in generation of corrupted pages.

## [1.5.1] - 2026-21-02

### Changed
- The MtG Card Downloader has been sped up slightly.

### Fixed
- Having guides with zero thickness no longer results in broken pdf output, but it still doesn't make sense 🤷‍♀️.
- Some guides incosistencies in the preview are now fixed.
- Exact broders of card backsides in the preview are no longer too big.
- Startup times have been slightly improved with big projects.
- Image backsides are now set correctly after downloading from MPCFill, now respecting the default backside option.
- Some corner cases of handling bad aspect ratios of cards have been addressed.
- The MtG Card Downloader now works again when downloading cards from Scryfall.

## [1.5.0] - 2026-04-02

### Added
- The geometry of the paper/card size popup are now saved between sessions.

### Changed
- The alignment pdf now also contains an alignment line for vertical alignment.
- The alignment pdf respects the users "Flip On" setting.
- The paper/card size popup now behaves more reasonable when resizing it and columns in the table.

### Fixed
- The MPCFill downloader will no longer crash when the xml contains a bad filename.
- In the MtG Downloader plugin, the backsides and settings checkboxes are now disabled once the download starts.
- Reordering cards now works as expected when multiple copies of the same card are present in the pdf.
- `.svg` files are now saved with accurate headers containing the size of cards and the page they are on.

## [1.4.1] - 2026-20-01

### Fixed
- The alignment test now applies the user's chosen backside rotation.

## [1.4.0] - 2026-19-01

### Added
-  There is now a filter available in the card grid that filters based on file names.

### Changed
- The extended guides are now a solid color, always picking the darker of the two guide colors.

### Fixed
- Opening an image browser, e.g. when choosing the default backside, while no cards are loaded in the project will no longer crash the app.

## [1.3.3] - 2026-12-01

### Added
- Under `Print Options` there is now a checkbox to determine whether to render the header on each page.

### Fixed
- Scrolling during drag-and-drop in the preview was reworked to make it more reliable and usable.
- When a bug happens during drag-and-drop that results in invalid card sorting the project will no longer break and result in startup crashes but the bugged reordering is instead ignored.

## [1.3.2] - 2026-08-01

### Fixed
- The app will now successfully generate sheets again when generating separate backsides.
- When generating separate backsides with a base pdf and backside offset or rotation, it will now correctly transform the right pages of the base pdf.

## [1.3.1] - 2026-08-01

### Fixed
- The card and page info now update directly when changing units.
- The scroll bars when drag-and-dropping now correctly scale the scroll speed based on how close to the preview edge the mouse is.

## [1.3.0] - 2026-08-01

### Added
- In the preview, you can now type a number to go to that page.
- You can also use Page-Up/Down to scroll pages in the preview.

### Fixed
- When margins are set to `Linked` everything will now correctly compute on the fly.
- The `Backside Rotation` option will now load correctly.
- When using backside offset/rotation with a base pdf, the base pdf will now align correctly.
- When using backsides, an extra erroneous transform is no longer applied to the frontside.
- The CLI tool will no longer timeout unexpectedly during cropping, leading to a generated pdf with missing images.
- An issue that caused project files from v1.0.3 and older not to load correctly was fixed.
- The alignment page was fixed and is no longer blank.

### Removed
- The `--cropper` argument was removed from the CLI tool, as it makes no sense to not enable it.

## [1.2.0] - 2025-26-12

### Added
- The card area now contains tiny on-boarding instructions when no cards are loaded.
- Dropping a text file onto the MtG Downloader Plugin will now insert the contents of that text file.
- A new (unfortunately not as niche as it should be) `Backside Rotation` option was added that allows specifying an angle at which to rotate backsides.
- The MtG Downloader Plugin now gives the user the option not to change settings.
- In the same vein, the Plugin has an option not to download backsides.
- You can now paste `$` followed by a Scryfall query into the MtG Downloader Plugin to download all the cards that the query returns.
- The progress bar in the MtG Downloader Plugin now gives a bit more detail on the progress.
- In the image browser (e.g. when selecting a backside) there is now a filter available, that is automatically focused when the window opens.

### Changed
- The `Image Format` option in the `Global Config` is now named `Image Compression` and has different options to more clearly state what the option does. The old setting will be automatically migrated.
- A new version of the Pdf library is now used, which brings with it a small speed-up.
- When setting the `Render to Png` option is used, the output `.png` files will now be named as the pages would be in a pdf document.
- If a page contains only a single card, the page will now be given the name of that card.
- The global controls in the card area are now no longer scrolling with the cards.
- In the card area, the `Remove All External Cards` button is now only shown when the project actually contains external cards.
- The `Reset All` button was relabeled to `Zero All` to make it clearer what it does.

### Fixed
- The options side-panel and the card area should no longer shrink such that parts of their contents are obstructed on small screens.
- When a card is removed from the project while the app runs, all widgets showing that card will now be properly reset.
- When an image file that is loaded into the app is renamed to remove/add `__` from the beginning of the file, it is now correctly shown/hidden.
- Using the `Fit` page size and `Mixed` card orientation the preview now shows the actual layout rather than the layout before those settings were chosen.
- With the `Render to Png` option, the document is no longer render bottom to top.

### Removed
- The `Wstartpage` theme is no shipped with the app.

## [1.1.4] - 2025-14-12

### Added
- Most project options can now be right-clicked to set their current value as default or reset them to default.
- A new button is available that resets all project settings to default.
- The CLI has the option `--ignore-user-defaults` if the user wants to initialize empty projects to original default values.
- The `Envelope` settings was added next to the `Bleed Edge` setting. It adds a bleed around all the cards rather than each individual card.
- When dropping `.pdf` files onto the app, they are automatically copied to the `res/base_pdfs` folder and made available as base pdfs without restarting the app.
- When dropping `.CUBE` files onto the app, they are automatically copied to the `res/cubes` folder and made available as color cubes without restarting the app.
- When dropping `.qss` files onto the app, they are automatically copied to the `res/styles` folder and made available as styles without restarting the app.

### Changed
- Empty projects in the CLI tool are now initialized respecting defaults.
- Documents are now rendered with document name and page number on top of each page, if there is enough space for it.
- The default preview width was increased to 512 pixels.
- The currently loaded project is now shown in the window title.

### Removed
- The default page size option was removed in favour of general default settings.
- Some tooltips that were no longer useful or accurate were removed.

## [1.0.4] - 2025-26-11

### Changed
- Enabled extended guides by default.
- Cutting guides will now always contain at least three dashes.

### Fixed
- The cli will no longer freeze when running with no images.
- Running the cli will no longer save a config.ini file.
- Loading the image database the first time will no longer emit an error.

## [1.0.3] - 2025-21-11

### Fixed
- Extended guides are now moved in the right direction when changing vertical margins.
- When switching to simple margins control it no longer happens that the layout changes unexpectedly.

## [1.0.2] - 2025-19-11

### Fixed
- The pathes exported in the .dxf file with the `Export Exact Guides` is now closed.

## [1.0.1] - 2025-18-11

### Changed
- The default units are now `mm`.
- The label for restoring card order was made more general to make sense with user settings.
- Selected color cube will now be applied to previews as well.

### Fixed
- Some settings will no longer get messed up when changing units.
- The backside of a card will now correctly update when resetting it to default.
- A potential bug in the pdf generation that could result in corrupt pdf files is now gone.

## [1.0.0] - 2025-16-11

### Added
- When right-clicking on cards in the card grid or in the preview a new context menu will show up that gives a number of options for changing how images are interpreted:
    - _Remove External Card_: Removes the card from the project. **Only visible if the card is an external card.**
    - _Reset Backside_: Resets the backside for this card back to the default. **Only visible if the card has a non-default backside and backsides are enabled.**
    - Bleed Options:
        - _Infer Input Bleed_: Default setting. The app will try to determine whether the image has a bleed edge or not.
        - _Assume Full Bleed_: The image has a full bleed edge.
        - _Assume No Bleed_: The image does not have any bleed edge.
    - Aspect Ratio Options: **Only visible if the image has an unexpected aspect ratio**
        - _Reset Aspect Ratio_: Reset the aspect ratio to the images original aspect ratio.
        - _Fix Aspect Ratio: Expand_: Expands the image in one dimension to make it have the expected aspect ratio.
        - _Fix Aspect Ratio: Stretch_: Stretches the image in one dimension to make it have the expected aspect ratio.
    - _Rotate Left_: Rotates the image by 90 degrees counter-clockwise.
    - _Rotate Right_: Rotates the image by 90 degrees clockwise.
- It is now possible to drag-and-drop images into the app, these are treated as external cards and can be removed in the context menu for each card.
- A toast notification will now show when a new version is available to download.
- A toast notification will now show when the cropper has finished working, giving details on what work was done.
- A toast notification will now show when there were errors when rendering a pdf.
- A toast notification will now show when the MtG Downloader plugin finished downloading.
- The backside offset option has been extended to also allow for vertical alignment.
- On common request, a donation option was added to the README.
- There are now two global options to choose how cards are sorted by default.
- When hovering a card image it will now show the name of the card, with some exceptions.
- A new `Render to Png` checkbox is now available that is the same as changing the old `Render Backend` option to `Png`.
- You can now split front- and backside pages into separate pdfs with the new `Separate Backsides-PDF` option.
- The app can now also load `.webp` files.
- An additional executable `proxy_pdf_cli` is available to run a full project cycle from the command line.

### Changed
- The render button now specifies `Render PDF` or `Render PNG` based on what setting the user has selected.
- The default output format is now set to Jpg at 100% quality.
- The base pdf is now also offset for backsides, which allows e.g. cutting from the back when using an autoplotter.
- When the MtG Downloader is done, the `Cancel` button will be relabled to `Close` to reduce confusion.
- The threshold for showing the bad aspect ratio warning was increased, reducing how often users get the warning when it's so miniscule they likely won't be able to notice distortion.
- The bad aspect ratio warning was changed to a bad rotation warning in cases where the ratio is the inverse of the expected ratio.
- Cards will now maintain their chose amount even when hidden (e.g. when they are declared a backside).
- Backsides will now unhide when the backside setting is disabled.

### Removed
- The `Render Backend` option was removed in favor of a `Render to Png` option.
- The `LibHaru` dependency was removed as it didn't have any benefits over the now default `PoDoFo` backend.
- The button to reset backside has been moved to a card's context menu.

### Fixed
- The window title now shows the correct name.
- Only 16 log files will be kept now, as opposed to the previous 256.
- When writing a .dxf file all cards will now be in the right positions.
- When writing a .dxf file a header with units will be included that will allow some apps to import the file with correct sizes.
- The print preview will now update when cards are added or removed at runtime.
- The app will no longer sometimes crash when a crop job needs to retry.
- The `Guides Thickness` will now be respected in the preview, as good as possible given technical restrictions.
- The guides are no longer sized incorrectly on first time opening the print preview.
- Changing some settings no longer causes unnecessary hiccups in the app.

## [0.15.0] - 2025-07-10

### Added
- New auto backside setting that makes front-back matching automatic based on file names.

### Changed
- Run cropper and pdf generation in a configurable thread pool for much faster turnaround.

### Fixed
- Increased tolerance for bad aspect ratio warning.

## [0.14.4] - 2025-27-09

### Fixed
- When adding a new paper/card size the initial values will now respect system locale
- When attempting to delete a paper/card size the

## [0.14.3] - 2025-27-09

### Fixed
- Fixed some precision issues with guides offset.
- Fixed other precision issues with extended guides.

## [0.14.2] - 2025-17-09

### Changed
- Extended guides are no longer hidden behind `Advanced Mode`.

### Fixed
- Backsides are hidden correctly again once selected.
- The preview will now correctly ignore the `Rounded` card corners when bleed is non-zero.
- The app will no longer experience a crash when custom sorting has been saved with images that were since deleted.

## [0.14.1] - 2025-11-09

### Changed
- The MTG decklist downloader now also supports MODO, MTGA, and simple card name lists.
- After downloading images from Scryfall the corners will be filled with some good approximation that should not be visible after rounding corners.

### Fixed
- The app will no longer crash when switching image folders in some corner cases.
- The image browser wll no longer have weird layout when less than six images are available.
- On the default backside, the spinner will now correctly disappear when changing the backside.
- When the cropper cleans up files when an input file is deleted it will now also clean up uncropped files.
- The MPCFill downloader will no longer fail random downloads with big lists.
- The MPCFill downloader will now use the correct backsides for each card.

## [0.14.0] - 2025-07-09

> [!NOTE]
> Many features are now hidden behind the `Advanced Mode`. Be sure to check that if you are missing anything!

### Added
- A new global option named `Advanced Mode`, defaulting to off, that is used to hide a bunch of advanced options. Note that this only hides options, it does not reset any options to defaults.
- Two popups for editing, adding, and removing paper and card sizes have been added.
- In the preview you can now sort cards via drag-n-drop. The alphabetical order can also be restored with a button on top of the preview.
- After generating previews the user will now be notified of images that have bad aspect ratios and will thus lead to distorted images in the final output.

### Changed
- Maximum values for margins are now more sensible in `Full` and `Linked` control.
- Cards are now always centered within the available margins.
- Browsing for images with native file dialogs has been replaced with a dedicated dialog in order to avoid confusion when users selected images outside of their images folder.

### Fixed
- In `Full` margins control, when reaching margins so tight that only one card fits the opposing margins will be moved to always allow a full card.
- The cards border appears again in the preview when the `Export Exact Guides` option is enabled.
- Extended guides are now positioned correctly with assymmetric margins.
- Exported exact guides are now correct again with assymmetric margins.
- The options are is now sized correctly to avoid vertical scrolling on initial startup.
- Combo boxes and spin boxes inside the options area now consume mouse wheel input when focused, aka selected by the user.
- Shortly flickering windows that could appear on startup and in some rare corner cases no longer appear.
- The default `Poker` card size has been fixed to have correct units.

## [0.13.0] - 2025-19-08

> [!NOTE]
> Be sure to check the changelog as this version has some important changes!

### Added
- New options to control margins were added:
    - `Auto`: Automatically compute the margins to be as small as possible.
    - `Simple`: Allow changing top-left margins only, giving the option to offset the cards.
    - `Full`: Gives control over all margins, allowing to offset the cards and also reduce the amount of cards on the page.
    - `Linked`: Gives control over a single value and forces all margins to be that value. Useful for example when working with setups where specifications require specific margins.
- When any option other than `Auto` is chosen for  margins the final margins are now visible in the print preview.
- The option `Card Orientation` is now available to allow for more layout control:
    - `Vertical`: Same as before, cards will be upright.
    - `Horizontal`: Cards are rotated by 90 degrees.
    - `Mixed`: First fill out as much as possible with vertical cards, then try to fill the rest of the space with horizontal cards.

### Changed
- Users should now place all images, with or without bleed edge, into the images folder. The app should then use the available information to determine whether the image has bleed edge or not.
- The MtG decklist downloader will now automatically change the relevant settings instead of warning the user of invalid settings.
- When downloading cards via the MtG decklist downloader the respective card backs will also be automatically downloaded and assigned to each card.

### Removed
- The `Allow Precropped` setting is no longer needed and has been removed.

### Fixed
- The MtG decklist downloader will no longer fail downloading cards with non-numeric collector numbers.
- The card size `Standard x2` is now treated as a valid option for the MtG decklist downloader.
- Extended guides are now rendered the same in the preview and the rendered pdf.
- A rare crash during shutdown was fixed.
- Folders are now always treated as absolute, which should fix issues with using image folders on other drives.
- The `Rounded` card corners option now also works when exporting pdf files with embedded jpg files.

### Contributors
- Big props to @ahernandezjr for contributing the code for margin control.

## [0.12.2] - 2025-03-08

### Added
- Common paper size option Ledger is now integrated into the app.

### Fixed
- The Legal paper size is now correctly oriented.
- The app will no longer crash on various operations that it performs on accidentally empty images.
- The app will no longer crash when working with images that can not correctly have their DPI calculated or somehow have a DPI of 0.
- Fetching front-sides of double faced cards from Scryfall will no longer fail.

### Contributors
- Thank you @ahernandezjr for contributions to improve general stability, the Ledger paper size, and fixes to the Legal page size.

## [0.12.1] - 2025-23-07

### Added
- Common paper size options A4+ and A3+ are now integrated into the app.
- Binaries for Ubuntu-ARM64 are now available.

### Fixed
- The app will not crash anymore when rendering a PDF with images that contain an alpha channel while having rounded corners enabled.

## [0.12.0] - 2025-12-07

### Added
- Rudimentary decklist downloader can be used to download MPCFill, Moxfield, and Archidekt lists, found via `Global Options` -> `Plugins`.
- A new option `Card Options` -> `Corners` that allows you to export a pdf with rounded corners.
- A new option `Print Options` -> `Flip On` adds possibility to flip the output on the top edge as opposed to usually on the left edge.
- A new option `Guides Options` -> `Corner Guides` allows disabling cutting guides in the corners of cards.

### Changed
- Renamed card size options to something more general. **Note: This change required the global config.ini to be reset**
- The `Guides Options` -> `Export Exact Guides` option now also generates a `.dxf` file.
- Extended guides will now only be rendered outside of the card area.
- Split spacing into two values for vertical and horizontal, by defaulting linking them to be same.
- Logically linked some more options, aka disabling them when other dependent options are disabled.

### Fixed
- Guides in the preview are now correct with non-filled pages.
- Png backend will now successfully generate images with all page sizes.
- Page and card sizes are recomputed on all relevant setting changes.
- Now folders that are not exactly inside the working directory (typically next to the executable) can be used as image folders.
- Images that contain alpha channels are read as-is, instead of discarding the alpha channel.
- Enabling both extended guides and cross guides will no longer show the print preview incorrectly.

## [0.11.0] - 2025-26-05

### Added
- You can now select in the UI how images are written to the pdf. This lets you pick jpg to reduce output file size. 

## [0.10.2] - 2025-26-05

### Fixed
- The config is saved with the correct filename.

## [0.10.1] - 2025-26-05

### Fixed
- Cards that are picked as backsides are now correctly removed from the output.

## [0.10.0] - 2025-26-05

### Added
- The program now logs work being done to a file
- You can now control guides thickness and length with an option
- The units in which measurements are displayed can now be changed via the global units option
- Guides can be set to full crosses instead of cross segments
- Cards can be separated in the final output via a spacing option

### Changed
- The different options sections are now collapsible
- To use custom margins you now have to tick a box first
- The option to enable guides on backsides is now on the guides section  
- The corner weight option was removed in favor of a guides offset option

### Fixed
- Custom margins now correctly offset backsides in the opposite direction
- The print preview will now respect the extended guides option
- Uncrop option will no longer override source images when settings change
- The included cards sizes for MtG cards now have the right corner radius (requires deleting config.ini to take effect)
- The included cards sizes for MtG novelty cards is now correct (requires deleting config.ini to take effect)

## [0.9.4] - 2025-08-05

### Changed
- The uncrop option is now doing a nicer version that works alright for borderless cards
- The output folder now has a reasonable name when generating with bleed edge
- The cropper has received a tiny speedup

### Fixed
- Cropped files are written with the correct size again, so the embedded DPI information is correct
- The cropper will no longer randomly fail reporting to be finished when uncropping is enabled
- The program can no longer be closed in the middle of rendering a PDF to avoid a crash
- Previews will no longe rbe regeerated on every startup
- When running with uncrop option the cropper will no longer get stuck in an infinte loop of cropping

### Removed
- A deprecated option that was inaccessible and would not affect the program was removed

## [0.9.3] - 2025-24-04

### Fixed
- Card size on pdf when generating with bleed edge is now correct again

## [0.9.2] - 2025-22-04

### Added
- Another render option which is labeled "Alignment Test" that prints a small two-page pdf that you can print to test alignment

## [0.9.1] - 2025-22-04

### Fixed
- Cropper will no longer rerun on every startup

## [0.9.0] - 2025-20-04

### Added
- Experimental option for custom card sizes
- Option to export exact guides to svg

### Changed
- Cutting guides now don't draw into the card post cutting anymore

## [0.8.1] - 2025-13-04

### Fixed
- The app will no longer crash when trying to write a pdf with PoDoFo if that file is already opened in another app
- Cards will no longer reset all their data during startup

## [0.8.0] - 2025-13-04

### Added
- Another render backend, PoDoFo, which can be used to render on top of an existing pdf
- Option for changing margins, default values are the same as previous margins
- Widget for showing some info about physical sizes of the prints

### Changed
- Bumped OpenCV dependency to version 4.11.0

## [0.7.1] - 2025-08-04

### Fixed
- Png files written by the app now have the correct CRC in the pHYs chunk, some programs didn't like the error, most didn't care, so this may not affect you

## [0.7.0] - 2025-07-04

### Changed
- Improved reliability of cropper
- Crop work now happens asynchronously, blocking of UI happens only when rendering now
- Moved preview cache to crop folder
- Jpg files written to the output folder now contain DPI data

### Fixed
- Color cube option will now save and load correctly

## [0.6.0] - 2025-31-03

### Added
- Option to output pdf files with jpg images embedded, use `PDF.Backend.Image.Format=Jpg` in config.ini
    - Determine quality with `PDF.Backend.Jpg.Quality=N`, where `N` is a whole number between `1` and `100`

## [0.5.6] - 2025-29-03

### Fixed
- Dummy cards will no longer accidentally show up in prints, potentially causing a crash
- Paper size "Fit" will now reliably print the right card layout

## [0.5.5] - 2025-29-03

### Fixed
- The card layout widget, shown when paper size is set to "Fit", should now stay visible

## [0.5.4] - 2025-29-03

### Fixed
- Ignore the png restriction for the minimal cropper, otherwise it'd be broken right now

## [0.5.3] - 2025-28-03

### Fixed
- Only work with pngs, will resave any images that don't fit this
- Correctly hide dummy widgets

## [0.5.2] - 2025-28-03

### Fixed
- All images written by the program now contain DPI information
- The printout notifying of excessive DPI has been fixed to not mix up file name and DPI

## [0.5.1] - 2025-28-03

### Fixed
- Cards now display correctly after changing column count of card are

## [0.5.0] - 2025-26-03

### Added
- A `Fit` option for paper size, to allow for generating perfect sized output.
- Include `pHYs` chunk in generated pngs, which contains DPI information.

### Fixed
- Implemented cutting guides for png backend

## [0.4.0] - 2025-25-03

### Added
- Hidden png output option, to use set `PDF.Backend=Png` in config.ini
    - Use `PDF.Backend.Png.Compression=N` to control compression level, where `N` is a whole number between `0` and `9`. Higher numbers are significantly slower.

### Changed
- Sort cards in alphanumeric order as good as possible. This only fails when rendering with oversized cards.

## [0.3.1] - 2025-09-03

### Fixed
- Card grid will correctly refresh again when enabling/disabling backside options.

## [0.3.0] - 2025-08-03

### Added
- Option for guides on backside.

### Changed
- Turn options sidebar into a scroll view to allow smaller windows.
- Use UTF-8 locale on Windows machines.
- Slightly reduced size of image cache.
- Improved visuals of cutting guides in preview.

### Fixed
- Correctly populate card grid when cropper has not run yet.
- Keep info popup centered even during startup.
- The card grid will no longer look glitchy when reducing the amount of columns.

## [0.2.0] - 2025-28-02

### Added
- Automatic minimal cropping work now happens when rendering the document. For the full functionality of the program you will still need to run the full cropper.

### Fixed
- Bleed edge spin box will not reset anymore when the side panel refreshes.

## [0.1.0] - 2025-23-02

### Added
- Corner weight option that allows for moving the cutting guides.
- Support for oversized cards in the preview.

### Changed
- Reduced size of default backside image.
- Hide all backside options when backsides are disabled.
- Improved cutting guides accuracy in preview.

### Fixed
- Cancelling color picker will not set color to black.
- Rendering lots of pages will not cause a crash anymore.
- Non-filled pages will be at the end of the document now instead of the start.
- The App is now correctly named "Proxy PDF Maker" so settings won't clash with the old Python app.
- Guides colors in the preview will display correctly now.

## [0.0.0] - 2025-16-02

### Added
- Initial release, with same features as [print-proxy-prep](https://github.com/preshtildeath/print-proxy-prep).
- Configurable preview resolution.
- Multiple themes, including possibility to add more themes.
- Cutting guides and backside offset shown in preview.
- Configurable page sizes.
- Possibility to load color cubes dynamically.
- F1 window with link to Issues page on GitHub.
