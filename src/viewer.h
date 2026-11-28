#pragma once

#include "common.h"
#include "decoder.h"
#include "folder.h"
#include "loader.h"
#include "save.h"
#include "updater.h"
#include "help.h"

#include <d2d1_1.h>
#include <d3d11.h>
#include <dwrite.h>
#include <dxgi1_2.h>

#include <functional>
#include <optional>
#include <unordered_map>

// Lance la création du device Direct3D sur un thread dès le démarrage du processus :
// c'est l'étape la plus lente du lancement (pilote GPU), elle se fait pendant le reste.
void StartGpuWarmup();

// %APPDATA%\CyImgView\settings.ini (créé au besoin)
std::wstring SettingsIniPath();

// Option « une seule fenêtre » : transmet le fichier à une fenêtre CyImgView déjà ouverte.
// Retourne true si elle l'a pris en charge (ce processus peut alors se terminer).
bool ForwardToRunningInstance(const std::wstring& path);

// --- Ouvrir avec (viewer_openwith.cpp) ---
// Une entrée du menu « Ouvrir avec » : application (path + args) ou action fournie par un plugin (run).
struct OpenWithEntry {
    std::wstring name;
    std::wstring path;                 // programme (.exe) ; vide pour une action de plugin
    std::wstring args = L"\"%1\"";     // arguments, %1 = chemin de l'image
    HICON icon = nullptr;              // facultatif, reste la propriété du fournisseur ; sinon icône du programme
    std::function<bool(const std::wstring& path, HWND owner)> run;  // défini : appelé à la place du lancement
};
// Fournisseur d'actions (plugins) : appelé à chaque ouverture du menu avec le fichier visé,
// ajoute à out les actions qui s'appliquent à ce fichier. Thread de l'interface uniquement.
using OpenWithProvider = std::function<void(const std::wstring& path, std::vector<OpenWithEntry>& out)>;
int RegisterOpenWithProvider(OpenWithProvider provider);  // renvoie un identifiant pour le retrait
void UnregisterOpenWithProvider(int id);
// Écrit une image BGRA prémultipliée en PNG dans %TEMP%\CyImgView\<nom de l'image>_modifié.png.
// Renvoie le chemin, ou une chaîne vide (error rempli) en cas d'échec. COM doit être initialisé.
void CleanTempExports(int maxAgeHours);  // supprime les anciens exports temporaires « Ouvrir avec »
std::wstring WriteTempPng(const uint8_t* pixels, uint32_t width, uint32_t height, uint32_t stride, bool hasAlpha,
                          const std::wstring& imageName, std::wstring& error);
void EnableDarkMenus();  // menus Win32 sombres (viewer_extra.cpp)

class Viewer {
    friend struct EditorIntegrationTest;
public:
    Viewer() = default;
    ~Viewer();

    bool Create(HINSTANCE inst, int show, const std::wstring& initialPath, const std::wstring& updatedFrom = L"");
    int Run();

private:
    enum class Btn { None, Open, New, Edit, SaveAs, Prev, Next, ZoomOut, ZoomIn, Fit, Actual, Rotate, Strip, Info, Help, Full, Update, Settings, Channel,
                     Slideshow, SlidePrev, SlidePlay, SlideNext, SlideLess, SlideMore, SlideShuffle, SlideExit, OpenWith };
    struct SettingRow {
        int id;
        D2D1_RECT_F rc;
    };

    // --- Mode édition (viewer_edit.cpp : outils et interface ; viewer_layers.cpp : calques, historique,
    // sélection ; viewer_effects.cpp : effets) ---
    enum class Tool { Hand, Brush, Eraser, Line, Arrow, Rect, Ellipse, Text, Fill, Picker, Crop, Select, Move, Gradient,
                      Plugin };  // Plugin : outil d'un plugin d'édition (EditState::ptool)
    enum class EditCmd {
        None, Panel, Tool, Color, Color2, SwapColors, CustomColor, Undo, Redo, Slider, FillToggle, GradToggle,
        RotL, RotR, FlipH, FlipV, ResizeMenu, ResizeOpt, SaveAs, OpenWith, Done, CropApply, CropCancel,
        LayerSelect, LayerEye, LayerNew, LayerDup, LayerDel, LayerUp, LayerDown, LayerMerge, LayerFlatten,
        BlendMenu, BlendOpt, FxMenu, FxPick, FxApply, FxCancel, FxPreview, FxReset,
        ModeTab, ModeCtl,  // Mode Développement : onglet d'un mode (arg = index), contrôle propre au mode (arg libre)
        PlugTool, PlugToolParam, PlugFxParam,
        FxTarget, FxPage, Extensions, Help
    };
    enum class EditMenu { None, Resize, Blend, Effects };
    enum EditSlider { kSlSize, kSlOpacity, kSlHardness, kSlLayerOpacity, kSlFx0,  // kSlFx0 + n : réglage n de l'effet
                      kSlPlugTool0 = kSlFx0 + 64 };                             // kSlPlugTool0 + n : paramètre n de l'outil de plugin
    struct EditButton {
        EditCmd cmd;
        int arg;
        D2D1_RECT_F rc;
        const wchar_t* tip;
    };
    struct Layer {
        ComPtr<ID2D1Bitmap1> bmp;  // taille du document, alpha prémultiplié ; jamais modifiée si l'historique la partage
        std::wstring name;         // vide : nom automatique (« Fond » pour num = 0, sinon « Calque num »)
        int num = 0;
        bool visible = true;
        float opacity = 1;
        int blend = 0;             // 0 normal, 1 produit, 2 écran, 3 incrustation, 4 obscurcir, 5 éclaircir, 6 différence, 7 addition
        uint64_t ver = 0;          // identifiant du contenu (change à chaque modification des pixels)
        // Editable objects retain their geometry; bmp is only their rendered cache.
        bool object = false;
        Tool objectTool = Tool::Rect;
        D2D1_POINT_2F a{}, b{};
        uint32_t objectColor = 0;
        float objectSize = 1, objectOpacity = 1;
        bool objectFill = false;
        std::wstring objectText;
        D2D1_MATRIX_3X2_F objectTransform = D2D1::Matrix3x2F::Identity();
        std::shared_ptr<std::vector<uint8_t>> mask;
        bool maskEnabled = true;
        ComPtr<ID2D1Bitmap1> masked;
        uint64_t maskedVer = 0;
    };
    struct LayerThumb {
        ComPtr<ID2D1Bitmap1> bmp;
        uint64_t ver = 0;
    };
    struct EditUndo {
        int layer = -1;                // >= 0 : pixels de ce calque seulement (bmp, ver)
        ComPtr<ID2D1Bitmap1> bmp;
        uint64_t ver = 0;
        std::vector<Layer> layers;     // layer < 0 : document complet
        int cur = 0;
        uint32_t w = 0, h = 0;
    };
    struct ComposeItem {
        ID2D1Bitmap1* bmp;
        float opacity;
        int blend;
    };
    struct EditState {
        bool active = false;
        std::vector<Layer> layers;  // de bas en haut
        int layer = 0;              // calque actif
        int layerSeq = 0;           // dernier numéro de « Calque n »
        uint64_t verSeq = 0;
        uint32_t w = 0, h = 0;
        bool hasAlpha = false;
        bool dirty = false;
        std::vector<EditUndo> undo, redo;
        Tool tool = Tool::Brush, prevTool = Tool::Brush;
        int ptool = -1;             // outil de plugin actif (tool == Tool::Plugin)
        uint32_t color = 0xE53935, color2 = 0xFFFFFF;
        float size = 8, fontSize = 48, opacity = 100, hardness = 100;
        bool fill = false, gradTransparent = false;
        // interaction en cours (coordonnées image)
        bool drawing = false, secondary = false, shift = false;
        D2D1_POINT_2F start{}, cur{};
        int slider = -1;            // curseur en cours de glissement
        D2D1_RECT_F sliderRc{};
        bool spacePan = false;
        EditMenu menu = EditMenu::None;
        D2D1_RECT_F menuAnchor{};
        bool cropValid = false;
        D2D1_RECT_F crop{};
        bool selValid = false;      // sélection rectangulaire (pixels entiers)
        D2D1_RECT_F sel{};
        bool textActive = false;
        D2D1_POINT_2F textPos{};
        std::wstring text;
        // pinceau / gomme : tracé accumulé (MAX) puis composé sur l'état d'origine du calque
        ComPtr<ID2D1Bitmap1> strokeBuf, strokeBase;
        float dabCarry = 0;
        D2D1_RECT_F moveSel{};      // outil Déplacer : sélection au début du glissement
        // affichage composé quand un calque visible n'est pas en mode Normal
        ComPtr<ID2D1Bitmap1> comp, scratch;
        std::vector<uint64_t> compSig;
        std::vector<LayerThumb> thumbs;
        // panneau Calques
        bool showLayers = true;
        int layerScroll = 0;
        int renaming = -1;
        std::wstring renameText;
        // effet en cours de réglage (aperçu en direct)
        int fx = -1;
        float fxVal[3]{};
        bool fxPreview = true, fxDirty = false;
        ComPtr<ID2D1Bitmap1> fxOut;
        uint64_t fxVer = 0;
        bool untitled = false, editMask = false, fxWhole = false;
        int fxPage = 0;
        D2D1_RECT_F galleryRect{};
        std::vector<ComPtr<ID2D1Bitmap1>> galleryThumbs;
        ComPtr<ID2D1Bitmap1> gallerySample;
        std::shared_ptr<int> galleryLifetime;
        std::vector<uint8_t> galleryStatus; // 0 pending, 1 running, 2 ready, 3 unavailable
        bool galleryBusy = false;
        ComPtr<ID2D1Bitmap1> fxSource;
        D2D1_MATRIX_3X2_F moveObjectTransform{};
    };
    struct ButtonRect {
        Btn id;
        D2D1_RECT_F rc;
        const wchar_t* glyph;
        const wchar_t* tip;
    };
    struct Tile {
        ComPtr<ID2D1Bitmap> bmp;
        D2D1_RECT_F dst;
    };
    struct GpuImage {
        std::wstring key;
        ImagePtr src;
        std::vector<Tile> tiles;
        uint64_t lastUse = 0;
        size_t frame = 0;  // image de l'animation actuellement dans les tuiles
    };
    struct GpuThumb {
        ComPtr<ID2D1Bitmap> bmp;
        ImagePtr src;
        uint64_t lastUse = 0;
    };
    struct ThumbEntry {
        ImagePtr img;
        uint64_t lastUse = 0;
    };

    static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
    LRESULT Handle(UINT msg, WPARAM wp, LPARAM lp);

    // Ressources graphiques
    bool CreateDeviceResources();
    void DiscardDeviceResources();
    bool CreateTargetBitmap();
    void ResizeSwapChain(UINT w, UINT h);
    void CreateTextFormats();
    void Render();
    void DrawImage(float cw, float ch, bool animating);
    void DrawHud(float cw, float ch);
    void DrawStrip(float cw, float ch, float alpha);
    void DrawInfoPanel(float cw, float ch);
    void ShowMetadata();
    cyhelp::Topic HelpTopic() const;
    void OpenHelp(const cyhelp::Topic& topic = {"", "", ""});
    void ShowInstalledPlugins();
    std::function<void(const std::wstring&)> m_helpLauncher; // Captures launches in integration tests.
    void DrawSettings(float cw, float ch);
    void OnSettingClicked(int id);
    void SaveSetting(const wchar_t* section, const wchar_t* key, int value);
    void DrawSpinner(float cx, float cy, float r, float alpha);
    void DrawCenteredMessage(float cw, float ch, const wchar_t* glyph, const std::wstring& line1, const std::wstring& line2);
    GpuImage* GetGpuImage(const ImagePtr& img, const std::wstring& key);
    ID2D1Bitmap* GetGpuThumb(const std::wstring& key);
    void PreUploadNeighbor();
    void SetColor(uint32_t rgb, float a);
    void FillRound(const D2D1_RECT_F& r, float radius, uint32_t rgb, float a);
    void Text(const std::wstring& s, IDWriteTextFormat* tf, const D2D1_RECT_F& r, uint32_t rgb, float a);

    // Fichiers / navigation
    void OpenPath(std::wstring path);
    void OpenDialog();
    void GoTo(int index);
    void Navigate(int delta);
    void RequestLoads();
    void RequestThumbs();
    void OnLoaded(LoadResult* r);
    void EnforceBudget();
    std::wstring Key(const std::wstring& path) const { return ToLower(path); }
    const FileEntry* Current() const { return m_index >= 0 && m_index < int(m_files.size()) ? &m_files[m_index] : nullptr; }
    void UpdateTitle();

    // Vue
    ImagePtr Shown() const { return m_cur ? m_cur : m_placeholder; }
    bool LogicalSize(float& w, float& h) const;      // taille affichée (rotation incluse)
    void FlipRot(bool& flip, int& rot) const;
    double FitZoom() const;
    D2D1_RECT_F ViewArea() const;
    void ApplyFit(bool animate);
    void ZoomTo(double z, POINT anchor, bool animate);
    void ZoomStep(double factor, POINT anchor);
    void ToggleActualFit(POINT anchor);
    void ClampPan(double& px, double& py, double zoom) const;
    void Rotate(int quarter);
    void ShowToast(const std::wstring& s, double seconds = 1.1);  // seconds : durée d'affichage
    void ToggleFullscreen();
    void Invalidate() { InvalidateRect(m_hwnd, nullptr, FALSE); }
    POINT ClientCenter() const;

    // Interaction
    Btn HitButton(POINT p) const;
    int HitStrip(POINT p) const;
    int HitNavZone(POINT p) const;  // -1 précédente, +1 suivante, 0 rien
    bool StripVisible() const;
    void OnMouseMove(POINT p, WPARAM wp);
    void OnButton(Btn b);
    void OnKey(WPARAM vk);
    void Poke();  // activité souris : réaffiche le HUD
    bool HudWanted() const;

    void LoadSettings();
    void SaveSettings();

    // Adaptateur CyInstaller unique (viewer_update.cpp).
public:
    using UpdateResult = cyupdate::Result;

private:
    void StartUpdateCheck(bool manual);
    void StartUpdaterLifecycle();
    bool InitializeViewer();
    void StopUpdater();
    void ShowUpdaterSetup();
    void SetAutomaticUpdates(bool enabled);
    void OnUpdateResult(UpdateResult* r);
    void ShowUpdateDialog();

    // Presse-papier, menu contextuel, canaux, animation (viewer_extra.cpp)
    void CopyToClipboard();
    void CopyPathToClipboard();
    void ShowContextMenu(POINT client);
    void RevealInExplorer();
    void SetChannel(int ch);      // canal seul : 0 = toutes les couleurs, 1..4 = R, V, B, alpha
    void ToggleChannel(int bit);  // case à cocher : combine les canaux (bit 0..3 = R, V, B, alpha)
    void CycleChannel(int delta);
    bool ChannelFull(uint32_t mask) const;       // affichage normal (rien à filtrer)
    bool ChannelKeepsAlpha(uint32_t mask) const;  // transparence appliquée à l'affichage
    std::wstring ChannelLabel(uint32_t mask) const;
    std::wstring ChannelDescription(uint32_t mask) const;
    void DrawTile(ID2D1Bitmap* bmp, const D2D1_RECT_F& dst, D2D1_INTERPOLATION_MODE mode, int mask = -1);
    void DrawChannelPanel(float cw, float ch);
    void UpdateChannelPreview();
    void SyncGpuFrame(GpuImage* g);
    ID2D1Bitmap* Logo();

    // Filtrage de l'image affichée (réglage « Filtrage » : automatique, pixels bruts, linéaire...)
    D2D1_INTERPOLATION_MODE FilterFor(float zoom, bool moving) const;
    void SetFilter(int f);
    static const wchar_t* FilterName(int f);

    // Diaporama (viewer_slideshow.cpp)
    void StartSlideshow();
    void StopSlideshow();
    void ToggleSlidePause();
    void ChangeSlideDelay(int dir);
    std::wstring SlideDelayLabel() const;
    int SlideTarget(int delta) const;
    void SlideGo(int delta, bool automatic);
    void OnSlideTimer();
    bool SlideKey(WPARAM vk);
    bool DrawSlideshow(float cw, float ch);
    void DrawSlideImage(const std::vector<Tile>& tiles, float W, float H, bool flip, int rot, float cw, float ch,
                        float scale, float opacity, bool moving);
    void DrawSlideBar(float cw, float ch, float a);  // logo de l'application (ressource PNG), chargé à la première utilisation  // envoie l'image courante de l'animation dans les tuiles  // hors BeginDraw : miniature de l'image pour le panneau Couches
    bool Animated() const { return m_cur && m_cur->FrameCount() > 1 && !m_edit.active; }
    const uint8_t* CurPixels() const;  // image affichée de l'animation (ou l'image fixe)
    void SyncAnimation();              // nouvelle image affichée : remet l'animation au début
    void ScheduleFrame();
    void OnAnimTimer();
    void StepFrame(int delta);
    void TogglePlay();

    // Enregistrer sous (viewer_edit.cpp)
    void SaveAs();
    void ReloadList();
    void ForgetFile(const std::wstring& path);

    // Mode édition : entrée / sortie, outils, interface (viewer_edit.cpp)
    bool BeginEdit();
    void NewDocument();
    bool InputText(const wchar_t* title, std::wstring& value);
    bool RenderObject(Layer& layer);
    void AddObject(Tool tool, D2D1_POINT_2F a, D2D1_POINT_2F b, const std::wstring& text = {});
    bool RequirePixels();
    void ShowLayerMenu(POINT client);
    void PaintMask(D2D1_POINT_2F a, D2D1_POINT_2F b);
    void PrepareMasks();
    void PrepareGallery();
    void PreparePluginGallery();
    ID2D1Bitmap1* EffectSource() const;
    void ApplyEffectResult(ComPtr<ID2D1Bitmap1> result);
    void OpenExtensions();
    bool WriteProject(const std::wstring& path, std::wstring& error);
    bool OpenProject(const std::wstring& path);
    bool EndEdit(bool ask);  // false si l'utilisateur annule
    void DrawEditUi(float cw, float ch);
    void DrawEditOverlay(float left, float top, float z);
    void DrawOptionsBar(float cw, float y, float h);
    void DrawEditMenu(float cw, float ch);
    void DrawSlider(int id, const D2D1_RECT_F& r, const wchar_t* tip);
    bool EditBtn(EditCmd cmd, int arg, const D2D1_RECT_F& r, const wchar_t* tip, bool active = false, bool enabled = true);
    void DrawToolIcon(Tool t, const D2D1_RECT_F& r, uint32_t col, float a);
    void IconLabel(const D2D1_RECT_F& r, const wchar_t* glyph, const std::wstring& label, uint32_t col, float a);
    void DrawShape(Tool t, D2D1_POINT_2F a, D2D1_POINT_2F b, uint32_t col, float size, bool fill);
    bool ImageRect(float& left, float& top, float& z) const;
    D2D1_POINT_2F ScreenToImage(POINT p) const;
    const EditButton* HitEdit(POINT p) const;
    bool EditMouseDown(POINT p, bool right, bool dbl);
    void EditMouseMove(POINT p);
    void EditMouseUp(POINT p);
    bool EditKey(WPARAM vk);
    bool EditChar(wchar_t c);
    bool EditWheel(POINT p, double notches);
    void EditCommand(EditCmd cmd, int arg);
    void SetTool(Tool t);
    float SliderT(int id) const;           // position 0..1 d'un curseur
    void SetSliderT(int id, float t);
    ComPtr<ID2D1Bitmap1> NewCanvas(uint32_t w, uint32_t h);
    bool DrawOn(ID2D1Bitmap1* target, const std::function<void()>& fn);
    bool DrawOnLayer(const std::function<void()>& fn, bool clipToSel = true);  // calque actif, limité à la sélection
    void TransformCanvas(EditCmd kind);
    void ResizeCanvas(uint32_t w, uint32_t h);
    void ApplyCrop();
    void FloodFill(D2D1_POINT_2F p, uint32_t rgb);
    void PickColor(D2D1_POINT_2F p, bool secondary);
    void CommitText();
    bool BeginStroke();
    void StrokeTo(D2D1_POINT_2F a, D2D1_POINT_2F b, bool dot);
    void ApplyGradient(D2D1_POINT_2F a, D2D1_POINT_2F b);
    void MoveLayerTo(float dx, float dy);
    bool ErasesToColor() const;  // fond d'une image opaque : la gomme peint la couleur secondaire

    // Calques, historique, sélection, presse-papier (viewer_layers.cpp)
    const Layer& CurLayer() const { return m_edit.layers[size_t(m_edit.layer)]; }
    Layer& CurLayer() { return m_edit.layers[size_t(m_edit.layer)]; }
    ID2D1Bitmap1* LayerImage(int i) const;  // pixels affichés (aperçu d'effet compris)
    void Touch(Layer& l) { l.ver = ++m_edit.verSeq; }
    std::wstring LayerName(const Layer& l) const;
    static const char* BlendKey(int mode);
    bool PushUndo();                          // copie du calque actif avant de le modifier
    void PushLayerSwap(ComPtr<ID2D1Bitmap1> bmp);  // remplace le calque actif (l'ancien part dans l'historique)
    void PushDocUndo();                       // avant une opération sur la pile ou une transformation
    void SetDocument(std::vector<ComPtr<ID2D1Bitmap1>> bmps, const D2D1_MATRIX_3X2_F& transform);  // nouvelles textures de tous les calques
    void TrimHistory();
    size_t EditBytes() const;
    bool CanAddLayer();
    void Undo();
    void Redo();
    void RestoreUndo(EditUndo& e, std::vector<EditUndo>& opposite);
    bool ComposeTo(ID2D1Bitmap1* target, const D2D1_MATRIX_3X2_F& xf, const std::vector<ComposeItem>& items);
    std::vector<ComposeItem> VisibleItems() const;
    bool NeedComposite() const;
    void PrepareEditFrame();  // hors BeginDraw : composition, aperçu d'effet, miniatures
    void DrawEditDocument(const D2D1_RECT_F& r, D2D1_INTERPOLATION_MODE mode);
    bool ReadBitmap(ID2D1Bitmap1* bmp, PixelBuffer& out, uint32_t& stride, const D2D1_RECT_U* rc = nullptr);
    bool ReadFlattened(PixelBuffer& out, uint32_t& stride, bool& alpha);
    void AddLayer(ComPtr<ID2D1Bitmap1> bmp, std::wstring name);
    void LayerCommand(EditCmd cmd, int arg);
    void DrawLayersPanel(float cw, float ch);
    D2D1_RECT_F LayersPanelRect(float cw, float ch) const;
    void SelectAll();
    void Deselect();
    void ClearSelection();
    void PasteAsLayer();
    bool WritePsd(const std::wstring& path, std::wstring& err);
    void DropEditGpu();  // perte du device : le document est perdu

    // Effets (viewer_effects.cpp)
    void OpenEffect(int fx);
    void CloseEffect(bool apply);
    void UpdateFxPreview();
    ComPtr<ID2D1Image> BuildEffect(ID2D1Image* input, std::vector<ComPtr<ID2D1Effect>>& keep);
    void DrawEffectPanel(float cw, float ch);
    static int EffectCount();  // effets intégrés ; m_edit.fx >= EffectCount() : effet d'un plugin
    static const char* EffectKey(int fx);

    // --- Plugins d'édition (viewer_editplugins.cpp, include/cyimg_edit_plugin.h) : effets, outils,
    // modes, actions « Ouvrir avec ». Chargés à la première utilisation. ---
    struct PlugHost;   // fonctions de l'hôte (CyImgEditHost)
    struct PlugState;  // état des outils et de l'effet de plugin en cours
    class EditMode;
    class PluginEditMode;
    void EnsureEditPlugins();
    void OnPluginJobs();  // calcul terminé (message kMsgPlugJob)
    void PluginCrashed(const std::wstring& what, const std::wstring& file, const std::wstring& where);
    void OpenPluginEffect(int i);
    void ClosePluginEffect(bool apply);
    void UpdatePluginFxPreview();
    void DrawPluginEffectPanel(float cw, float ch);
    void DrawEffectsMenu(float cw, float ch);
    void PluginParamCmd(bool tool, int arg);
    float PluginSliderT(bool tool, int k) const;
    void SetPluginSliderT(bool tool, int k, float t);
    int PluginToolCount() const;
    void DrawPluginToolIcon(int i, const D2D1_RECT_F& r, uint32_t col, float a);
    float DrawPluginToolParams(float x, float y, float h);
    std::wstring PluginToolHint() const;
    const wchar_t* PluginToolName(int i) const;  // info-bulle (nom et raccourci), valable jusqu'à la fin
    void SetPluginTool(int i);
    void ActivatePluginTool(bool on);
    bool PluginToolDown(D2D1_POINT_2F ip, bool right, bool dbl);
    void PluginToolMove(POINT p);
    void PluginToolUp(D2D1_POINT_2F ip);
    void PluginToolCancel();
    bool PluginToolKey(WPARAM vk);
    void DrawPluginToolOverlay(float left, float top, float z);
    std::vector<std::shared_ptr<EditMode>> NewPluginModes();
    std::shared_ptr<PlugState> m_plug;

    // --- Mode Développement : modes du mode édition (viewer_modes.h / .cpp) et Développement
    // (viewer_develop.cpp, develop_effect.cpp). La Retouche est le mode 0 ; ses fonctions suivent. ---
    class EditMode;
    class RetouchMode;
    class DevelopMode;
    void InitEditModes();
    EditMode& Mode() const;
    void SwitchEditMode(int i);
    std::shared_ptr<EditMode> NewDevelopMode();
    float DrawModeTabs(float x, float y, float h);
    D2D1_RECT_F EditViewArea(float cw, float ch) const;
    const wchar_t* EditModeCursor();  // nullptr : curseurs de la Retouche
    float DrawRetouchTopButtons(float x, float by, float bs);
    void DrawRetouchSide(float cw, float ch);
    void DrawRetouchOverlay(float left, float top, float z);
    bool RetouchMouseDown(POINT p, bool right, bool dbl);
    void RetouchMouseMove(POINT p);
    void RetouchMouseUp(POINT p);
    bool RetouchKey(WPARAM vk);
    bool RetouchChar(wchar_t c);
    bool RetouchWheel(POINT p, double notches);
    std::vector<std::shared_ptr<EditMode>> m_modes;  // créés à la première édition, gardés jusqu'à la fin
    int m_mode = 0;                                  // mode actif (conservé d'une édition à l'autre)

    HWND m_hwnd = nullptr;
    HINSTANCE m_inst = nullptr;
    std::wstring m_exeDir, m_iniPath, m_projectPath;
    Decoder m_decoder;
    std::unique_ptr<Loader> m_loader;

    ComPtr<ID2D1Factory1> m_factory;
    ComPtr<IDWriteFactory> m_dwrite;
    ComPtr<ID3D11Device> m_d3d;
    ComPtr<ID2D1Device> m_d2dDevice;
    ComPtr<IDXGISwapChain1> m_swap;
    ComPtr<ID2D1Bitmap1> m_target;
    ComPtr<ID2D1DeviceContext> m_dc;
    ComPtr<ID2D1RenderTarget> m_rt;  // = m_dc, interface de dessin commune
    bool m_occluded = false;
    bool m_usingWarp = false;
    ComPtr<ID2D1SolidColorBrush> m_brush;
    ComPtr<ID2D1BitmapBrush> m_checker;
    ComPtr<ID2D1LinearGradientBrush> m_shade;
    ComPtr<ID2D1PathGeometry> m_spinnerGeo;
    ComPtr<ID2D1StrokeStyle> m_roundStroke;
    ComPtr<IDWriteTextFormat> m_tfTitle, m_tfSub, m_tfSmall, m_tfCenter, m_tfLabel, m_tfToast, m_tfBig;
    ComPtr<IDWriteTextFormat> m_tfIcon, m_tfIconMid, m_tfIconBig;
    bool m_startMaximized = false;
    float m_scale = 1.0f;  // DPI / 96

    std::vector<FileEntry> m_files;
    std::unordered_map<std::wstring, int> m_pathIndex;
    std::wstring m_folder;
    int m_index = -1;
    int m_lastDir = 1;

    std::unordered_map<std::wstring, ImagePtr> m_fullCache;
    std::unordered_map<std::wstring, std::wstring> m_failed;
    std::unordered_map<std::wstring, ThumbEntry> m_thumbCache;
    std::vector<GpuImage> m_gpu;
    std::unordered_map<std::wstring, GpuThumb> m_gpuThumbs;
    size_t m_budget = 1ull << 30;
    uint64_t m_tick = 0;

    ImagePtr m_cur, m_placeholder;
    std::wstring m_error;
    bool m_loading = false;
    double m_loadStart = 0;

    double m_zoom = 1, m_zoomT = 1;
    double m_panX = 0, m_panY = 0, m_panXT = 0, m_panYT = 0;
    bool m_fit = true;
    int m_userRot = 0;

    bool m_fullscreen = false;
    WINDOWPLACEMENT m_wpPrev{sizeof(WINDOWPLACEMENT)};
    bool m_showStrip = true, m_showInfo = false;
    float m_hud = 1.0f;
    double m_lastActivity = 0;
    POINT m_mouse{-1, -1};
    bool m_mouseInside = false;
    bool m_dragging = false;
    bool m_rightPanning = false, m_rightEditInteraction = false;
    POINT m_dragStart{};
    double m_dragPanX = 0, m_dragPanY = 0;
    std::wstring m_toast;
    double m_toastTime = -10, m_toastDur = 1.1;
    double m_stripPos = 0, m_stripPosT = 0;
    int m_thumbReqLo = -1, m_thumbReqHi = -1, m_thumbReqIndex = -1;
    double m_lastFrame = 0;
    bool m_preuploadPending = false;
    int m_preuploadsLeft = 2;  // envois GPU anticipés autorisés depuis le dernier changement d'image
    std::vector<ButtonRect> m_buttons;

    EditState m_edit;
    std::vector<EditButton> m_editButtons, m_prevEditButtons;
    std::optional<EditButton> m_editHover;  // bouton survolé (image précédente), pendant DrawEditUi
    bool m_gpuSwitchPending = false;
    float m_editRefLong = 0;

    std::unique_ptr<cyupdate::Client> m_updater;
    std::wstring m_updateVersion, m_updatedFrom, m_updateResumePath;
    std::wstring m_initialPath;
    int m_startShow = SW_SHOWNORMAL;
    bool m_initializing = false;
    bool m_updateInitialized = false, m_updateStartupChecked = false;
    bool m_pendingManualUpdate = false, m_updateClosePending = false;
    bool m_updateAvailable = false, m_updateChecking = false;

    // Paramètres (panneau, enregistrés dans settings.ini)
    bool m_showSettings = false;
    bool m_singleInstance = false, m_autoUpdate = true;
    std::vector<SettingRow> m_settingRows;
    D2D1_RECT_F m_settingsPanel{};  // grand côté de la dernière image éditée (mise à l'échelle des tailles d'outil)
    std::vector<SaveFormat> m_saveFormats;

    // Vue d'un canal seul (0 = RVB, 1 = R, 2 = V, 3 = B, 4 = alpha), en niveaux de gris
    std::wstring m_chanLabel;
    uint32_t m_chanMask = 15;  // canaux affichés : 1 rouge, 2 vert, 4 bleu, 8 alpha
    ComPtr<ID2D1Effect> m_channelFx;
    ComPtr<ID2D1Bitmap> m_logo;
    bool m_showChannels = false;  // panneau « Couches » : aperçu de chaque canal, clic pour choisir
    struct ChannelRow {
        int ch;
        D2D1_RECT_F rc;
    };
    std::vector<ChannelRow> m_channelRows;
    ComPtr<ID2D1Bitmap1> m_chanPreview;
    ImagePtr m_chanPreviewSrc;
    size_t m_chanPreviewFrame = 0;
    int m_chanPreviewRot = -1;
    // Animation (GIF, WebP...) de m_cur
    ImagePtr m_animImg;
    size_t m_frame = 0;
    bool m_playing = true;
    double m_frameDue = 0;

    // Diaporama
    bool m_slideshow = false, m_slidePaused = false, m_slideWasFull = false, m_slideShuffle = false;
    int m_slideDelay = 5;              // secondes par image (settings.ini [slideshow] delay)
    std::vector<Tile> m_fadeTiles;     // image sortante du fondu enchaîné
    float m_fadeW = 0, m_fadeH = 0;
    bool m_fadeFlip = false;
    int m_fadeRot = 0;
    double m_fadeStart = -10;

    // Filtrage : 0 automatique, 1 pixels bruts, 2 linéaire, 3 cubique, 4 cubique haute qualité, 5 anisotrope
    int m_filter = 0;
    int m_filterBeforeRaw = 0;  // touche N : bascule pixels bruts <-> filtrage précédent

    // --- Ouvrir avec (viewer_openwith.cpp) ---
public:
    struct OpenWithMenu {          // sous-menu Win32 construit pour un fichier
        HMENU menu = nullptr;      // détruit par le menu parent (ou par l'appelant s'il est seul)
        std::vector<OpenWithEntry> items;
        std::vector<HBITMAP> bitmaps;  // icônes des lignes, libérées par le destructeur
        UINT first = 0;
        ~OpenWithMenu();
    };
    bool OpenWith(const OpenWithEntry& e, const std::wstring& path);   // lance l'application (toast si échec)
    void ShowOpenWithMenu(POINT clientPt, const std::wstring& path);   // menu « Ouvrir avec » pour ce fichier
    void EditOpenWith();              // mode édition : envoie l'image modifiée (PNG temporaire)
    D2D1_RECT_F m_editOpenWithRc{};
    void BuildOpenWithMenu(OpenWithMenu& m, const std::wstring& path, UINT firstId);  // identifiants firstId..+511
    bool OpenWithCommand(OpenWithMenu& m, UINT cmd, const std::wstring& path);       // false : pas une commande du menu
    // Tests : CYIMG_OPENWITH_DUMP=<fichier> écrit le menu au lieu de l'afficher ; CYIMG_OPENWITH_RUN=<n> choisit la ligne n
    static bool OpenWithTestMode();
    static UINT OpenWithTestCmd(const OpenWithMenu& m);

private:
    void ShowOpenWithForCurrent();   // bouton de la barre d'outils / Ctrl+Maj+O
    void EnsureOpenWith();           // lecture de [openwith] à la première utilisation
    void SaveOpenWith();
    void AddOpenWithApp();
    void EditOpenWithApp(int i);
    float OpenWithSettingsHeight();
    float DrawOpenWithSettings(float left, float right, float y);  // section du panneau Paramètres, renvoie la hauteur
    void OnOpenWithSetting(int id);
    ID2D1Bitmap* OpenWithIcon(const std::wstring& exe);  // icône du programme pour le panneau Paramètres

    std::vector<OpenWithEntry> m_openWith;  // applications configurées
    bool m_openWithLoaded = false;
    int m_openWithSel = -1;                 // ligne choisie dans le panneau Paramètres
    std::unordered_map<std::wstring, ComPtr<ID2D1Bitmap>> m_openWithIcons;
    ComPtr<ID2D1RenderTarget> m_openWithIconsRt;  // cible qui a créé les icônes (perte du device : on les refait)
    float m_settingsScroll = 0;             // défilement du panneau Paramètres (molette)
    bool m_settingsScrollToOpenWith = false;
};
