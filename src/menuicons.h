#pragma once

#include <QIcon>

class QAction;
class QObject;

// Icons for the entries of the menu bar. They are painted for the current colour
// scheme, so call refresh() after the scheme changes.
namespace MenuIcons {

enum class Id {
    // File
    New, Open, Recent, RecentFile, ClearList, Save, SaveAs, Print, CloseImage, Quit,
    // Edit
    Undo, Redo, Cut, Copy, CopyMerged, Paste, PasteNewLayer, PasteNewImage, Delete, FillSelection,
    SelectAll, Deselect, InvertSelection, ModifySelection, Grow, Shrink, Feather,
    // View
    ZoomIn, ZoomOut, ZoomFit, ZoomSelection, ActualSize, PixelGrid, Rulers,
    Units, Pixels, Inches, Centimeters,
    // Image
    Resize, CanvasSize, RotateCw, RotateCcw, Rotate180, FlipHorizontal, FlipVertical, Crop, Flatten,
    // Layers
    AddLayer, DeleteLayer, DuplicateLayer, MergeDown, ImportLayer, LayerUp, LayerDown, FlipLayer,
    RotateZoomLayer, LayerProperties, LayerVisibility,
    // Adjustments
    AutoLevel, BrightnessContrast, HueSaturation, Levels, Curves, InvertColors, Sepia, Posterize,
    BlackAndWhite, Threshold, ColorBalance, Exposure, HighlightsShadows, TemperatureTint, InvertAlpha,
    // Effects
    RepeatEffect,
    Artistic, InkSketch, OilPainting, PencilSketch,
    Blurs, Fragment, GaussianBlur, MotionBlur, RadialBlur, SurfaceBlur, Blur, ZoomBlur,
    Distort, Bulge, Crystalize, Dents, FrostedGlass, Pixelate, PolarInversion, TileReflection, Twist,
    Noise, AddNoise, Median, Quantize, ReduceNoise,
    Object, DropShadow,
    Photo, Glow, RedEye, Sharpen, SoftenPortrait, Vignette,
    Render, Clouds, JuliaFractal, MandelbrotFractal, Turbulence,
    Stylize, EdgeDetect, Emboss, Morphology, Outline, Relief,
    // Extended effects (effects/pack)
    BlackWhitePlus, ColorBalancePlus, CombinedAdjustments, Transparency, HueSaturationPlus,
    Dream, OilPaintPlus, Pastel, GaussianBlurPlus, ColorEffects, ComplementaryColors,
    Fill, FillClipboard, FillFile,
    ApplyAlphaMask, PasteAlpha, AlphaToGray, GrayToAlpha, BevelObject, FeatherObject,
    InnerShadowObject, OutlineObject, DropShadowPlus,
    LevelHorizon, MemeMaker, PhotoAdjustments, RemoveDust, VignettePlus, SharpenClassic,
    SharpenLandscape, SeamCarving,
    Calendar, Flames, Chart, Dimensions, Gradients, GridCheckerboard, PolygonStar,
    SelectionEffects, BevelSelection, BlurSelectionEdge, FeatherSelectionEdge,
    InnerShadowSelection, OutlineSelection,
    EdgeDetectClassic, FloydSteinberg, TextEffects, TextFunFactory,
    Plugins, Plugin, PluginsFolder,
};

QIcon icon(Id id);

// Gives a menu entry its icon and returns the entry. For a submenu, pass its
// menuAction().
QAction *assign(QAction *action, Id id);

// Repaints the icons of every entry below `root` for the current colour scheme.
void refresh(QObject *root);

} // namespace MenuIcons
