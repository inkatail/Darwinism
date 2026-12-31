#pragma once

#include <QColor>
#include <QRectF>

class QPainter;

namespace Glyph {
enum Id {
    None,
    Back, Forward, ViewIcons, ViewList, ViewColumns, ViewCoverFlow, Arrange, Share, Tags,
    QuickLook, Action, Search, Dropdown, Fullscreen, Plus, Close, Eject, Disclosure, DisclosureOpen,
    PathArrow, ClearField, NewItem,
    TbPath, TbEject, TbBurn, TbNewFolder, TbDelete, TbConnect, TbInfo, TbCustomize,
    SbRecents, SbDesktop, SbHome, SbApplications, SbDocuments, SbDownloads, SbMovies, SbMusic,
    SbPictures, SbFolder, SbDrive, SbRemovable, SbNetwork, SbTrash, SbDiskImage, SbSmartFolder, SbPhone,
    SbComputer, SbLaptop, SbPc, SbAirDrop,
    SbMacMini, SbMacPro, SbMacProCylinder, SbXserve, SbAirportExpress, SbAirportExtreme, SbAirportTower, SbTimeCapsule,
};

void paint(QPainter &p, Id id, const QRectF &box, const QColor &color);
void paintEmbossed(QPainter &p, Id id, const QRectF &box, const QColor &color, const QColor &emboss);
// Returns false when the referenced Mavericks toolbar mask is unavailable or
// the current design/state is not covered, so the caller can use paintEmbossed.
bool paintToolbar(QPainter &p, Id id, const QRectF &box, const QColor &color, const QColor &emboss);
void paintSidebar(QPainter &p, Id id, const QRectF &box, const QColor &color, const QColor &emboss);
bool hasSidebarArt(Id id);

enum Light { CloseLight, MinimizeLight, ZoomLight };
void trafficLight(QPainter &p, const QRectF &r, Light which, bool active, bool showSymbol, bool pressed,
                  bool disabled = false);

void fullscreenButton(QPainter &p, const QRectF &r, bool dark);

void tagDot(QPainter &p, const QPointF &centre, qreal radius, const QColor &fill, bool outline = true);
}
