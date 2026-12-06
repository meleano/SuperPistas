#include "ui/hud.hpp"
#include "world/car_mesh_gen.hpp"
#include <cstdio>
#include <cmath>

namespace sp {

namespace {

void formatRaceTime(float sec, char* buf, size_t n) {
    if (sec < 0.0f) sec = 0.0f;
    int totalCs = static_cast<int>(sec * 100.0f + 0.5f);
    int mins = totalCs / 6000;
    int secs = (totalCs / 100) % 60;
    int cs   = totalCs % 100;
    std::snprintf(buf, n, "%02d:%02d.%02d", mins, secs, cs);
}

const char* medalNameForTime(float t, const MedalTimes& m, Vec4& outColor) {
    if (t <= m.authorSec) {
        outColor = {0.12f, 0.96f, 0.52f, 1.0f};
        return "MEDALLA AUTOR";
    }
    if (t <= m.goldSec) {
        outColor = {1.0f, 0.84f, 0.16f, 1.0f};
        return "MEDALLA ORO";
    }
    if (t <= m.silverSec) {
        outColor = {0.82f, 0.88f, 0.95f, 1.0f};
        return "MEDALLA PLATA";
    }
    if (t <= m.bronzeSec) {
        outColor = {0.88f, 0.52f, 0.24f, 1.0f};
        return "MEDALLA BRONCE";
    }
    outColor = {0.65f, 0.70f, 0.78f, 1.0f};
    return "COMPLETADO";
}

// Visual display order for the 16-piece symmetric 2x8 Editor Palette
// (keeps enum integer IDs backwards-compatible with saved .spista files!)
static constexpr EditorPieceType kEditorPaletteOrder[kEditorPalettePieceCount] = {
    EditorPieceType::Straight,
    EditorPieceType::Boost,
    EditorPieceType::Ice,
    EditorPieceType::TurnLeft,
    EditorPieceType::TurnRight,
    EditorPieceType::BankLeft,
    EditorPieceType::BankRight,
    EditorPieceType::Tunnel,
    EditorPieceType::RampUp,
    EditorPieceType::RampDown,
    EditorPieceType::Jump,
    EditorPieceType::Loop360,
    EditorPieceType::Wallride,
    EditorPieceType::WallrideLeft,
    EditorPieceType::Checkpoint,
    EditorPieceType::Finish
};

} // namespace

RacingHud::Layout RacingHud::computeLayout(float vw, float vh, SteerMode mode, bool autoGas) const {
    Layout L{};
    float padX = 34.0f;
    float padBottom = 26.0f;
    float btnW = 138.0f;
    float btnH = 128.0f;
    float gap = 16.0f;

    // 1. Driving touch pads
    if (mode == SteerMode::ButtonsLeft) {
        L.btnLeft  = {padX, vh - padBottom - btnH, btnW, btnH};
        L.btnRight = {padX + btnW + gap, vh - padBottom - btnH, btnW, btnH};
        L.btnGas   = {vw - padX - btnW, vh - padBottom - btnH, btnW, btnH};
        L.btnBrake = {vw - padX - btnW * 2.0f - gap, vh - padBottom - btnH, btnW, btnH};
    } else if (mode == SteerMode::SplitThumbs || mode == SteerMode::SplitPlusTilt) {
        float bigW = 168.0f;
        float bigH = 144.0f;
        float auxH = 82.0f;
        L.btnLeft  = {padX, vh - padBottom - bigH, bigW, bigH};
        L.btnRight = {vw - padX - bigW, vh - padBottom - bigH, bigW, bigH};
        L.btnBrake = {padX, L.btnLeft.y - 16.0f - auxH, bigW, auxH};
        if (autoGas) {
            L.btnBrakeAlt = {vw - padX - bigW, L.btnRight.y - 16.0f - auxH, bigW, auxH};
            L.hasBrakeAlt = true;
            L.btnGas = {0, 0, 0, 0};
        } else {
            L.btnGas = {vw - padX - bigW, L.btnRight.y - 16.0f - auxH, bigW, auxH};
        }
    } else {
        float bigW = 168.0f;
        float bigH = 142.0f;
        L.btnLeft  = {0, 0, 0, 0};
        L.btnRight = {0, 0, 0, 0};
        L.btnBrake = {padX, vh - padBottom - bigH, bigW, bigH};
        L.btnGas   = {vw - padX - bigW, vh - padBottom - bigH, bigW, bigH};
    }

    // Top-left direct Track Selector & Level Editor buttons right beneath track title card
    L.btnOpenTracks = {32.0f, 88.0f, 159.0f, 40.0f};
    L.btnOpenEditor = {199.0f, 88.0f, 159.0f, 40.0f};

    // Top-right compact utility buttons
    float topY = 20.0f;
    float smH = 46.0f;
    float smGap = 8.0f;
    float rightEdge = vw - padX;
    auto placeRight = [&](float w) -> Rect {
        rightEdge -= w;
        Rect r{rightEdge, topY, w, smH};
        rightEdge -= smGap;
        return r;
    };
    L.btnPause     = placeRight(56.0f);
    L.btnRestart   = placeRight(68.0f);
    L.btnRespawn   = placeRight(60.0f);
    L.btnCam       = placeRight(80.0f);
    L.btnSteerMode = placeRight(102.0f);

    // 2. Main Menu overlay (sleek left-side card over live 3D hypercar showcase!)
    float mmX = 48.0f;
    float mmW = 490.0f;
    float mmInner = mmW - 56.0f;
    float mmHalf = (mmInner - 14.0f) * 0.5f;
    L.mmCampaign    = {mmX + 28.0f, 246.0f, mmInner, 74.0f};
    L.mmNewCampaign = {mmX + 28.0f + mmInner - 122.0f, 246.0f, 122.0f, 74.0f};
    L.mmTracks      = {mmX + 28.0f, 336.0f, mmInner, 64.0f};
    L.mmEditor      = {mmX + 28.0f, 414.0f, mmInner, 64.0f};
    L.mmLivery      = {mmX + 28.0f, 520.0f, mmHalf + 48.0f, 54.0f};
    L.mmExit        = {mmX + 28.0f + mmHalf + 62.0f, 520.0f, mmHalf - 48.0f, 54.0f};

    // 3. Pause menu centered card
    float cardW = 600.0f;
    float cardH = 548.0f;
    float cx = vw * 0.5f - cardW * 0.5f;
    float cy = vh * 0.5f - cardH * 0.5f;
    float innerW = cardW - 56.0f;
    float halfW = (innerW - 14.0f) * 0.5f;

    L.pResume  = {cx + 28.0f, cy + 84.0f, innerW, 48.0f};
    L.pRestart = {cx + 28.0f, cy + 140.0f, halfW, 44.0f};
    L.pRespawn = {cx + 28.0f + halfW + 14.0f, cy + 140.0f, halfW, 44.0f};
    L.pTrack   = {cx + 28.0f, cy + 212.0f, halfW, 44.0f};
    L.pAudio   = {cx + 28.0f + halfW + 14.0f, cy + 212.0f, halfW, 44.0f};
    L.pSteer   = {cx + 28.0f, cy + 264.0f, halfW, 44.0f};
    L.pAuto    = {cx + 28.0f + halfW + 14.0f, cy + 264.0f, halfW, 44.0f};
    L.pCam     = {cx + 28.0f, cy + 316.0f, halfW, 44.0f};
    L.pQuality = {cx + 28.0f + halfW + 14.0f, cy + 316.0f, halfW, 44.0f};
    L.pGhost   = {cx + 28.0f, cy + 368.0f, halfW, 44.0f};
    L.pLivery  = {cx + 28.0f + halfW + 14.0f, cy + 368.0f, halfW, 44.0f};
    L.pHome    = {cx + 28.0f, cy + 474.0f, halfW, 48.0f};
    L.pExit    = {cx + 28.0f + halfW + 14.0f, cy + 474.0f, halfW, 48.0f};

    // 4. Finish overlay buttons
    L.btnFinishNext   = {vw * 0.5f - 266.0f, vh * 0.5f + 104.0f, 174.0f, 58.0f};
    L.btnFinishRetry  = {vw * 0.5f - 82.0f,  vh * 0.5f + 104.0f, 124.0f, 58.0f};
    L.btnFinishTracks = {vw * 0.5f + 52.0f,  vh * 0.5f + 104.0f, 106.0f, 58.0f};
    L.btnFinishHome   = {vw * 0.5f + 168.0f, vh * 0.5f + 104.0f, 98.0f,  58.0f};

    // 5. Track Selector full-screen overlay (2 tabs + 2 columns x 5 rows grid)
    float tsPadX = 48.0f;
    float tsAreaW = vw - tsPadX * 2.0f;
    float cGapX = 16.0f;
    float cGapY = 12.0f;
    float cW = (tsAreaW - cGapX) * 0.5f;
    float startY = 104.0f;
    float cH = (vh - startY - 22.0f - cGapY * 4.0f) / 5.0f;

    L.tsTabOfficial = {438.0f, 24.0f, 206.0f, 48.0f};
    L.tsTabCustom   = {656.0f, 24.0f, 214.0f, 48.0f};
    L.tsClose       = {vw - tsPadX - 124.0f, 24.0f, 124.0f, 48.0f};
    L.tsHome        = {vw - tsPadX - 256.0f, 24.0f, 122.0f, 48.0f};

    for (int i = 0; i < Track::kTrackCount; ++i) {
        int col = i % 2;
        int row = i / 2;
        L.tsCards[static_cast<size_t>(i)] = {
            tsPadX + col * (cW + cGapX),
            startY + row * (cH + cGapY),
            cW,
            cH
        };
    }
    for (int i = 0; i < RaceHudState::kMaxSavedCustomTracks; ++i) {
        const Rect& cr = L.tsCards[static_cast<size_t>(i)];
        L.tsCustomDelete[static_cast<size_t>(i)] = {cr.x + cr.w - 48.0f,  cr.y + cr.h - 42.0f, 36.0f, 32.0f};
        L.tsCustomEdit[static_cast<size_t>(i)]   = {cr.x + cr.w - 156.0f, cr.y + cr.h - 42.0f, 100.0f, 32.0f};
    }
    const Rect& customCard = L.tsCards[static_cast<size_t>(Track::kCustomTrackIdx)];
    L.tsEditCustom = {customCard.x + customCard.w - 138.0f, customCard.y + customCard.h - 46.0f, 124.0f, 36.0f};

    // 5. Level Editor UI layout
    float edRe = vw - 22.0f;
    auto edRight = [&](float w) -> Rect {
        edRe -= w;
        Rect r{edRe, 18.0f, w, 48.0f};
        edRe -= 6.0f;
        return r;
    };
    L.edBack    = edRight(86.0f);
    L.edTest    = edRight(112.0f);
    L.edSave    = edRight(98.0f);
    L.edCircuit = edRight(106.0f);
    L.edShare   = edRight(114.0f);
    L.edImport  = edRight(80.0f);
    L.edClear   = edRight(92.0f);
    L.edUndo    = edRight(104.0f);

    // Left 4-way 3D camera D-pad (X lateral + Y elevation) + central re-center button
    float dpX = 22.0f;
    float dpY = 216.0f;
    float dpSz = 52.0f;
    float dpGap = 5.0f;
    L.edCamUp     = {dpX + dpSz + dpGap,            dpY,                      dpSz, dpSz};
    L.edCamLeft   = {dpX,                           dpY + dpSz + dpGap,       dpSz, dpSz};
    L.edCamCenter = {dpX + dpSz + dpGap,            dpY + dpSz + dpGap,       dpSz, dpSz};
    L.edCamRight  = {dpX + (dpSz + dpGap) * 2.0f,   dpY + dpSz + dpGap,       dpSz, dpSz};
    L.edCamDown   = {dpX + dpSz + dpGap,            dpY + (dpSz + dpGap)*2.0f, dpSz, dpSz};

    // Right 3D Depth (forward/back) + Zoom (+/-) + Full-Track Overview (TODO)
    float rColW = 58.0f;
    float rColH = 52.0f;
    float rColGap = 8.0f;
    float rZoomX = vw - 22.0f - rColW;
    float rDepthX = rZoomX - rColGap - rColW;
    L.edDepthFwd  = {rDepthX, 216.0f, rColW, rColH};
    L.edDepthBack = {rDepthX, 276.0f, rColW, rColH};
    L.edZoomIn    = {rZoomX,  216.0f, rColW, rColH};
    L.edZoomOut   = {rZoomX,  276.0f, rColW, rColH};
    L.edOverview  = {rDepthX, 336.0f, rColW * 2.0f + rColGap, 44.0f};

    // Bottom 2-row Tactile Piece Palette (symmetric 8 + 8 = 16 pieces)
    float palPad = 24.0f;
    float pGap = 8.0f;
    float pRowH = 62.0f;
    float row2PalY = vh - 16.0f - pRowH;
    float row1PalY = row2PalY - pGap - pRowH;
    L.edPaletteTopY = row1PalY - 12.0f;

    float palW = vw - palPad * 2.0f;
    float w8 = (palW - pGap * 7.0f) / 8.0f;
    for (int i = 0; i < 8; ++i) {
        L.edPieces[static_cast<size_t>(i)] = {palPad + i * (w8 + pGap), row1PalY, w8, pRowH};
    }
    for (int i = 0; i < 8 && (8 + i) < kPieceBtnCount; ++i) {
        L.edPieces[static_cast<size_t>(8 + i)] = {palPad + i * (w8 + pGap), row2PalY, w8, pRowH};
    }

    return L;
}

DriveInput RacingHud::evaluateInput(const InputState& raw, float virtW, float virtH,
                                    AppMode mode, bool autoGas, SteerMode steerMode, bool paused, bool finished,
                                    int trackSelectTab, int savedCustomCount, bool hasCampaignProgress, bool canNextCampaign) {
    DriveInput out{};
    Layout L = computeLayout(virtW, virtH, steerMode, autoGas);

    // ========================================================================
    // MODE 0: MAIN MENU (Live 3D Showcase)
    // ========================================================================
    if (mode == AppMode::MainMenu) {
        orbitPointerId_ = -1;
        pinchPointerId_ = -1;
        for (const auto& p : raw.pointers) {
            if (!p.active || !p.justPressed) continue;
            float vx = p.x * virtW;
            float vy = p.y * virtH;
            if (hasCampaignProgress && L.mmNewCampaign.contains(vx, vy)) {
                out.restartCampaignPressed = true;
                return out;
            }
            if (L.mmCampaign.contains(vx, vy)) { out.startCampaignPressed = true; return out; }
            if (L.mmTracks.contains(vx, vy))   { out.openTrackSelectPressed = true; return out; }
            if (L.mmEditor.contains(vx, vy))   { out.openEditorPressed = true; return out; }
            if (L.mmLivery.contains(vx, vy))   { out.liveryCyclePressed = true; return out; }
            if (L.mmExit.contains(vx, vy))     { out.exitPressed = true; return out; }
        }
        return out;
    }

    // ========================================================================
    // MODE A: TRACK SELECTOR OVERLAY (Official 9 + Saved Custom Tracks)
    // ========================================================================
    if (mode == AppMode::TrackSelect) {
        orbitPointerId_ = -1;
        pinchPointerId_ = -1;
        for (const auto& p : raw.pointers) {
            if (!p.active || !p.justPressed) continue;
            float vx = p.x * virtW;
            float vy = p.y * virtH;

            if (L.tsTabOfficial.contains(vx, vy)) { out.trackSelectTab = 0; return out; }
            if (L.tsTabCustom.contains(vx, vy))   { out.trackSelectTab = 1; return out; }
            if (L.tsHome.contains(vx, vy))        { out.openMainMenuPressed = true; return out; }
            if (L.tsClose.contains(vx, vy))       { out.closeOverlayPressed = true; return out; }

            if (trackSelectTab == 0) {
                if (L.tsEditCustom.contains(vx, vy)) { out.openEditorPressed = true; return out; }
                for (int i = 0; i < Track::kOfficialTrackCount; ++i) {
                    if (L.tsCards[static_cast<size_t>(i)].contains(vx, vy)) {
                        out.selectedTrackIndex = i;
                        return out;
                    }
                }
                // Card #10 on Official tab opens "MIS PISTAS" tab directly!
                if (L.tsCards[static_cast<size_t>(Track::kCustomTrackIdx)].contains(vx, vy)) {
                    out.trackSelectTab = 1;
                    return out;
                }
            } else {
                int count = std::clamp(savedCustomCount, 0, RaceHudState::kMaxSavedCustomTracks);
                for (int i = 0; i < count; ++i) {
                    if (L.tsCustomDelete[static_cast<size_t>(i)].contains(vx, vy)) {
                        out.deleteCustomTrackSlot = i;
                        return out;
                    }
                    if (L.tsCustomEdit[static_cast<size_t>(i)].contains(vx, vy)) {
                        out.editCustomTrackSlot = i;
                        return out;
                    }
                    if (L.tsCards[static_cast<size_t>(i)].contains(vx, vy)) {
                        out.selectedCustomTrackSlot = i;
                        return out;
                    }
                }
                // "+ NUEVA PISTA" card sits right after the saved custom tracks
                int newIdx = std::min(count, Track::kTrackCount - 1);
                if (L.tsCards[static_cast<size_t>(newIdx)].contains(vx, vy)) {
                    out.newCustomTrackPressed = true;
                    return out;
                }
            }
        }
        if (raw.hwPauseToggle) out.closeOverlayPressed = true;
        return out;
    }

    // ========================================================================
    // MODE B: TACTILE SNAP LEVEL EDITOR (with 3D Camera D-pad, Depth, Zoom & Pinch)
    // ========================================================================
    if (mode == AppMode::Editor) {
        edUpHeld_ = false;
        edDownHeld_ = false;
        edLeftHeld_ = raw.keyLeft;
        edRightHeld_ = raw.keyRight;
        edDepthFwdHeld_ = raw.keyGas;
        edDepthBackHeld_ = raw.keyBrake;
        edZoomInHeld_ = false;
        edZoomOutHeld_ = false;

        auto isNavControl = [&](float vx, float vy) -> bool {
            return L.edCamUp.contains(vx, vy) || L.edCamDown.contains(vx, vy) ||
                   L.edCamLeft.contains(vx, vy) || L.edCamRight.contains(vx, vy) ||
                   L.edCamCenter.contains(vx, vy) || L.edDepthFwd.contains(vx, vy) ||
                   L.edDepthBack.contains(vx, vy) || L.edZoomIn.contains(vx, vy) ||
                   L.edZoomOut.contains(vx, vy) || L.edOverview.contains(vx, vy);
        };

        // Collect free viewport pointers (for 1-finger orbit or 2-finger pinch + pan)
        int vpIds[2] = {-1, -1};
        float vpX[2] = {0, 0};
        float vpY[2] = {0, 0};
        int vpCount = 0;

        for (const auto& p : raw.pointers) {
            if (!p.active) continue;
            float vx = p.x * virtW;
            float vy = p.y * virtH;

            if (p.justPressed) {
                if (L.edBack.contains(vx, vy))      { out.openTrackSelectPressed = true; return out; }
                if (L.edTest.contains(vx, vy))      { out.editorTestPressed = true; return out; }
                if (L.edSave.contains(vx, vy))      { out.editorSavePressed = true; return out; }
                if (L.edCircuit.contains(vx, vy))   { out.editorCloseCircuitPressed = true; return out; }
                if (L.edShare.contains(vx, vy))     { out.editorSharePressed = true; return out; }
                if (L.edImport.contains(vx, vy))    { out.editorImportPressed = true; return out; }
                if (L.edClear.contains(vx, vy))     { out.editorClearPressed = true; return out; }
                if (L.edUndo.contains(vx, vy))      { out.editorUndoPressed = true; return out; }
                if (L.edCamCenter.contains(vx, vy)) { out.editorCenterPressed = true; return out; }
                if (L.edOverview.contains(vx, vy))  { out.editorOverviewPressed = true; return out; }

                bool hitPalette = false;
                for (int i = 0; i < kPieceBtnCount; ++i) {
                    if (L.edPieces[static_cast<size_t>(i)].contains(vx, vy)) {
                        out.editorAddPiece = static_cast<int>(kEditorPaletteOrder[i]);
                        hitPalette = true;
                        break;
                    }
                }
                if (hitPalette) return out;
            }

            // Continuous held 3D navigation buttons (D-pad X/Y + Depth + Zoom)
            if (L.edCamUp.contains(vx, vy))     { edUpHeld_ = true; continue; }
            if (L.edCamDown.contains(vx, vy))   { edDownHeld_ = true; continue; }
            if (L.edCamLeft.contains(vx, vy))   { edLeftHeld_ = true; continue; }
            if (L.edCamRight.contains(vx, vy))  { edRightHeld_ = true; continue; }
            if (L.edDepthFwd.contains(vx, vy))  { edDepthFwdHeld_ = true; continue; }
            if (L.edDepthBack.contains(vx, vy)) { edDepthBackHeld_ = true; continue; }
            if (L.edZoomIn.contains(vx, vy))    { edZoomInHeld_ = true; continue; }
            if (L.edZoomOut.contains(vx, vy))   { edZoomOutHeld_ = true; continue; }

            if (vy > 76.0f && vy < L.edPaletteTopY && !isNavControl(vx, vy) && vpCount < 2) {
                vpIds[vpCount] = p.id;
                vpX[vpCount] = vx;
                vpY[vpCount] = vy;
                ++vpCount;
            }
        }

        out.editorMoveX     = (edRightHeld_ ? 1.0f : 0.0f) - (edLeftHeld_ ? 1.0f : 0.0f);
        out.editorMoveY     = (edUpHeld_ ? 1.0f : 0.0f) - (edDownHeld_ ? 1.0f : 0.0f);
        out.editorMoveDepth = (edDepthFwdHeld_ ? 1.0f : 0.0f) - (edDepthBackHeld_ ? 1.0f : 0.0f);
        out.editorZoomHold  = (edZoomInHeld_ ? 1.0f : 0.0f) - (edZoomOutHeld_ ? 1.0f : 0.0f);

        if (vpCount == 2) {
            // 2-finger pinch-to-zoom + 2-finger screen pan!
            float dx = vpX[1] - vpX[0];
            float dy = vpY[1] - vpY[0];
            float dist = std::sqrt(dx * dx + dy * dy);
            float midX = 0.5f * (vpX[0] + vpX[1]);
            float midY = 0.5f * (vpY[0] + vpY[1]);
            if (pinchPointerId_ == vpIds[1] && orbitPointerId_ == vpIds[0]) {
                out.editorPinchDelta = dist - prevPinchDist_;
                out.editorPanDeltaX  = midX - prevPinchMidX_;
                out.editorPanDeltaY  = midY - prevPinchMidY_;
            }
            orbitPointerId_ = vpIds[0];
            pinchPointerId_ = vpIds[1];
            prevPinchDist_  = dist;
            prevPinchMidX_  = midX;
            prevPinchMidY_  = midY;
        } else if (vpCount == 1) {
            pinchPointerId_ = -1;
            if (orbitPointerId_ == vpIds[0]) {
                out.editorOrbitDeltaX = vpX[0] - prevOrbitX_;
                out.editorOrbitDeltaY = vpY[0] - prevOrbitY_;
            }
            orbitPointerId_ = vpIds[0];
            prevOrbitX_ = vpX[0];
            prevOrbitY_ = vpY[0];
        } else {
            orbitPointerId_ = -1;
            pinchPointerId_ = -1;
        }

        if (raw.hwPauseToggle) out.openTrackSelectPressed = true;
        return out;
    }

    // ========================================================================
    // MODE C: RACING (Active / Paused / Finished)
    // ========================================================================
    orbitPointerId_ = -1;
    leftHeld_ = raw.keyLeft;
    rightHeld_ = raw.keyRight;
    brakeHeld_ = raw.keyBrake;
    gasHeld_ = raw.keyGas;

    float steerTouch = 0.0f;

    Rect combinedSteerZone{
        L.btnLeft.x - 16.0f,
        L.btnLeft.y - 22.0f,
        (L.btnRight.x + L.btnRight.w) - L.btnLeft.x + 32.0f,
        L.btnLeft.h + 44.0f
    };

    for (const auto& p : raw.pointers) {
        if (!p.active) continue;
        float vx = p.x * virtW;
        float vy = p.y * virtH;

        if (finished) {
            if (p.justPressed) {
                if (canNextCampaign && L.btnFinishNext.contains(vx, vy)) out.nextCampaignTrackPressed = true;
                else if (L.btnFinishRetry.contains(vx, vy) || L.btnRestart.contains(vx, vy)) out.restartPressed = true;
                else if (L.btnFinishTracks.contains(vx, vy)) out.openTrackSelectPressed = true;
                else if (L.btnFinishHome.contains(vx, vy))   out.openMainMenuPressed = true;
            }
            continue;
        }

        if (paused) {
            if (p.justPressed) {
                if (L.pResume.contains(vx, vy) || L.btnPause.contains(vx, vy)) { out.pauseTogglePressed = true; continue; }
                if (L.pRestart.contains(vx, vy)) { out.restartPressed = true; continue; }
                if (L.pRespawn.contains(vx, vy)) { out.respawnPressed = true; continue; }
                if (L.pTrack.contains(vx, vy))   { out.openTrackSelectPressed = true; continue; }
                if (L.pAudio.contains(vx, vy))   { out.audioTogglePressed = true; continue; }
                if (L.pSteer.contains(vx, vy))   { out.steerModeTogglePressed = true; continue; }
                if (L.pAuto.contains(vx, vy))    { out.autoGasTogglePressed = true; continue; }
                if (L.pCam.contains(vx, vy))     { out.cameraTogglePressed = true; continue; }
                if (L.pQuality.contains(vx, vy)) { out.qualityTogglePressed = true; continue; }
                if (L.pGhost.contains(vx, vy))   { out.ghostTogglePressed = true; continue; }
                if (L.pLivery.contains(vx, vy))  { out.liveryCyclePressed = true; continue; }
                if (L.pHome.contains(vx, vy))    { out.openMainMenuPressed = true; continue; }
                if (L.pExit.contains(vx, vy))    { out.exitPressed = true; continue; }
            }
            continue;
        }

        // Top-bar one-shot actions
        if (p.justPressed) {
            if (L.btnOpenTracks.contains(vx, vy)) { out.openTrackSelectPressed = true; continue; }
            if (L.btnOpenEditor.contains(vx, vy)) { out.openEditorPressed = true; continue; }
            if (L.btnPause.contains(vx, vy))      { out.pauseTogglePressed = true; continue; }
            if (L.btnRestart.contains(vx, vy))    { out.restartPressed = true; continue; }
            if (L.btnRespawn.contains(vx, vy))    { out.respawnPressed = true; continue; }
            if (L.btnCam.contains(vx, vy))        { out.cameraTogglePressed = true; continue; }
            if (L.btnSteerMode.contains(vx, vy))  { out.steerModeTogglePressed = true; continue; }
        }

        if (steerMode == SteerMode::ButtonsLeft) {
            if (combinedSteerZone.contains(vx, vy)) {
                float mid = (L.btnLeft.x + L.btnLeft.w + L.btnRight.x) * 0.5f;
                if (vx < mid) { leftHeld_ = true; steerTouch = -1.0f; }
                else          { rightHeld_ = true; steerTouch = 1.0f; }
                continue;
            }
        } else if (steerMode == SteerMode::SplitThumbs || steerMode == SteerMode::SplitPlusTilt) {
            Rect leftHit{L.btnLeft.x - 20.0f, L.btnLeft.y - 8.0f, L.btnLeft.w + 36.0f, L.btnLeft.h + 26.0f};
            Rect rightHit{L.btnRight.x - 16.0f, L.btnRight.y - 8.0f, L.btnRight.w + 36.0f, L.btnRight.h + 26.0f};
            if (leftHit.contains(vx, vy))  { leftHeld_ = true; continue; }
            if (rightHit.contains(vx, vy)) { rightHeld_ = true; continue; }
        }

        Rect brakeHit{L.btnBrake.x - 14.0f, L.btnBrake.y - 14.0f, L.btnBrake.w + 28.0f, L.btnBrake.h + 24.0f};
        if (L.btnBrake.w > 0.0f && brakeHit.contains(vx, vy)) { brakeHeld_ = true; continue; }
        if (L.hasBrakeAlt) {
            Rect altHit{L.btnBrakeAlt.x - 14.0f, L.btnBrakeAlt.y - 14.0f, L.btnBrakeAlt.w + 28.0f, L.btnBrakeAlt.h + 24.0f};
            if (altHit.contains(vx, vy)) { brakeHeld_ = true; continue; }
        }

        if (L.btnGas.w > 0.0f) {
            Rect gasHit{L.btnGas.x - 14.0f, L.btnGas.y - 14.0f, L.btnGas.w + 28.0f, L.btnGas.h + 24.0f};
            if (gasHit.contains(vx, vy)) { gasHeld_ = true; continue; }
        }
    }

    if (steerMode == SteerMode::SplitThumbs || steerMode == SteerMode::SplitPlusTilt) {
        steerTouch = (rightHeld_ ? 1.0f : 0.0f) - (leftHeld_ ? 1.0f : 0.0f);
    }

    float keySteer = (raw.keyRight ? 1.0f : 0.0f) - (raw.keyLeft ? 1.0f : 0.0f);
    if (std::fabs(raw.padSteer) > 0.08f) {
        out.steer = raw.padSteer;
    } else if (std::fabs(steerTouch) > 0.01f) {
        out.steer = steerTouch;
    } else if (std::fabs(keySteer) > 0.01f) {
        out.steer = keySteer;
    } else if (steerMode == SteerMode::TiltOnly || steerMode == SteerMode::SplitPlusTilt) {
        out.steer = raw.tiltSteer;
    } else {
        out.steer = 0.0f;
    }

    out.brake = std::max(brakeHeld_ ? 1.0f : 0.0f, raw.padBrake);
    if (autoGas) {
        out.throttle = (out.brake > 0.25f) ? 0.0f : 1.0f;
        if (gasHeld_ || raw.padThrottle > 0.1f) out.throttle = 1.0f;
    } else {
        out.throttle = std::max(gasHeld_ ? 1.0f : 0.0f, raw.padThrottle);
    }

    if (raw.hwRestart) out.restartPressed = true;
    if (raw.hwRespawn) out.respawnPressed = true;
    if (raw.hwCamToggle) out.cameraTogglePressed = true;
    if (raw.hwPauseToggle) out.pauseTogglePressed = true;

    return out;
}

void RacingHud::render(UiRenderer& ui, const RaceHudState& st) const {
    float vw = ui.width();
    float vh = ui.height();
    Layout L = computeLayout(vw, vh, st.steerMode, st.autoGas);

    const Vec4 panelDark{0.05f, 0.08f, 0.14f, 0.78f};
    const Vec4 panelBorder{0.25f, 0.78f, 1.0f, 0.55f};
    const Vec4 accentOrange{1.0f, 0.42f, 0.08f, 1.0f};
    const Vec4 accentCyan{0.10f, 0.88f, 1.0f, 1.0f};
    const Vec4 accentGreen{0.14f, 0.92f, 0.48f, 1.0f};
    const Vec4 white{0.97f, 0.98f, 1.0f, 1.0f};

    auto drawBtn = [&](const Rect& r, const char* txt, const Vec4& fill, const Vec4& border, float sc) {
        ui.drawChamferRect(r.x, r.y, r.w, r.h, 9.0f, fill);
        ui.drawRectOutline(r.x, r.y, r.w, r.h, 2.2f, border);
        if (txt) {
            ui.drawText(txt, r.x + r.w * 0.5f, r.y + r.h * 0.5f - sc * 3.5f, sc, white, true);
        }
    };

    // ========================================================================
    // RENDER MODE 0: MAIN MENU (Live 3D Stadium + Hypercar Showcase!)
    // ========================================================================
    if (st.mode == AppMode::MainMenu) {
        // Subtle left-side dark gradient scrim so the right 3D car showcase shines!
        float mmX = 48.0f;
        float mmW = 490.0f;
        ui.drawChamferRect(mmX, 34.0f, mmW, vh - 68.0f, 20.0f, {0.04f, 0.07f, 0.13f, 0.86f});
        ui.drawRect(mmX, 34.0f, 7.0f, vh - 68.0f, accentOrange);
        ui.drawRectOutline(mmX, 34.0f, mmW, vh - 68.0f, 2.5f, panelBorder);

        // Title & tagline
        ui.drawText("SUPERPISTAS", mmX + 28.0f, 64.0f, 5.2f, white, false);
        ui.drawText("ESTADIO ARCADE DE PRECISION", mmX + 28.0f, 114.0f, 2.0f, accentCyan, false);
        ui.drawRect(mmX + 28.0f, 140.0f, mmW - 56.0f, 2.5f, accentOrange);

        // Campaign & garage progress strip
        char statsBuf[72];
        std::snprintf(statsBuf, sizeof(statsBuf), "CAMPANA %d/%d  -  MEDALLAS: %d  -  PROPIAS: %d",
                      st.campaignCompletedCount, Track::kOfficialTrackCount,
                      st.totalMedalPoints, st.savedCustomCount);
        ui.drawChamferRect(mmX + 28.0f, 160.0f, mmW - 56.0f, 44.0f, 8.0f, {0.08f, 0.13f, 0.22f, 0.92f});
        ui.drawText(statsBuf, mmX + mmW * 0.5f, 174.0f, 1.55f, accentGreen, true);

        // Primary Campaign CTA (INICIAR CAMPANA vs CONTINUAR CAMPANA + NUEVA)
        bool hasProg = (st.campaignCompletedCount > 0);
        if (hasProg) {
            Rect mainCamp = L.mmCampaign;
            mainCamp.w -= (L.mmNewCampaign.w + 10.0f);
            ui.drawChamferRect(mainCamp.x, mainCamp.y, mainCamp.w, mainCamp.h, 12.0f, {0.82f, 0.34f, 0.06f, 0.96f});
            ui.drawRectOutline(mainCamp.x, mainCamp.y, mainCamp.w, mainCamp.h, 2.8f, {1.0f, 0.72f, 0.22f, 1.0f});
            ui.drawText("CONTINUAR CAMPANA", mainCamp.x + mainCamp.w * 0.5f, mainCamp.y + 16.0f, 2.25f, white, true);
            TrackMeta nextM = Track::metaForTrack(st.campaignNextTrackIdx);
            ui.drawText(nextM.name, mainCamp.x + mainCamp.w * 0.5f, mainCamp.y + 46.0f, 1.45f, {1.0f, 0.90f, 0.72f, 0.95f}, true);

            drawBtn(L.mmNewCampaign, "DESDE 01", {0.16f, 0.22f, 0.34f, 0.95f}, accentOrange, 1.75f);
        } else {
            ui.drawChamferRect(L.mmCampaign.x, L.mmCampaign.y, L.mmCampaign.w, L.mmCampaign.h, 12.0f, {0.82f, 0.34f, 0.06f, 0.96f});
            ui.drawRectOutline(L.mmCampaign.x, L.mmCampaign.y, L.mmCampaign.w, L.mmCampaign.h, 2.8f, {1.0f, 0.72f, 0.22f, 1.0f});
            ui.drawText("INICIAR CAMPANA", L.mmCampaign.x + L.mmCampaign.w * 0.5f, L.mmCampaign.y + 18.0f, 2.65f, white, true);
            ui.drawText("9 CIRCUITOS PROGRESIVOS (TUTORIAL A EXTREMO)",
                        L.mmCampaign.x + L.mmCampaign.w * 0.5f, L.mmCampaign.y + 48.0f, 1.40f, {1.0f, 0.90f, 0.72f, 0.95f}, true);
        }

        // Secondary main buttons
        drawBtn(L.mmTracks, "ELEGIR PISTA  (OFICIALES Y MIS PISTAS)", {0.07f, 0.38f, 0.56f, 0.95f}, accentCyan, 1.85f);
        drawBtn(L.mmEditor, "EDITOR DE PISTAS 3D", {0.34f, 0.14f, 0.54f, 0.95f}, {0.82f, 0.48f, 1.0f, 1.0f}, 2.15f);

        // Live Livery Selector + Exit
        const CarLivery& liv = CarVisuals::livery(st.liveryIndex);
        char livBuf[40];
        std::snprintf(livBuf, sizeof(livBuf), "COLOR: %s", liv.name);
        drawBtn(L.mmLivery, livBuf, {liv.baseColor.x * 0.32f, liv.baseColor.y * 0.32f, liv.baseColor.z * 0.32f, 0.96f}, liv.baseColor, 1.75f);
        drawBtn(L.mmExit, "SALIR", {0.42f, 0.09f, 0.10f, 0.94f}, {1.0f, 0.28f, 0.24f, 1.0f}, 2.0f);

        // Subtle live showcase badge on bottom-right
        ui.drawChamferRect(vw - 320.0f, vh - 68.0f, 276.0f, 38.0f, 8.0f, {0.04f, 0.07f, 0.13f, 0.72f});
        ui.drawText("V1.2 - MOTOR PBR NATIVO C++20", vw - 182.0f, vh - 55.0f, 1.45f, {0.75f, 0.88f, 0.98f, 0.90f}, true);
        return;
    }

    // ========================================================================
    // RENDER MODE A: TRACK SELECTOR SCREEN (Official 9 + Saved Custom Tracks!)
    // ========================================================================
    if (st.mode == AppMode::TrackSelect) {
        ui.drawRect(0, 0, vw, vh, {0.02f, 0.04f, 0.09f, 0.88f});
        ui.drawText("CIRCUITOS", 48.0f, 24.0f, 3.8f, white, false);
        ui.drawText(st.trackSelectTab == 0
                        ? "9 PISTAS OFICIALES + ACCESO A MIS PISTAS"
                        : "TUS PISTAS CREADAS Y VALIDADAS EN EL EDITOR",
                    48.0f, 66.0f, 1.65f, accentCyan, false);

        // Tabs: OFICIALES (9) | MIS PISTAS (N)
        char tabCustBuf[32];
        std::snprintf(tabCustBuf, sizeof(tabCustBuf), "MIS PISTAS (%d)", st.savedCustomCount);
        bool onOff = (st.trackSelectTab == 0);
        drawBtn(L.tsTabOfficial, "OFICIALES (9)",
                onOff ? Vec4{0.08f, 0.44f, 0.62f, 0.96f} : Vec4{0.08f, 0.12f, 0.20f, 0.88f},
                onOff ? accentCyan : panelBorder, 1.85f);
        drawBtn(L.tsTabCustom, tabCustBuf,
                !onOff ? Vec4{0.40f, 0.16f, 0.62f, 0.96f} : Vec4{0.08f, 0.12f, 0.20f, 0.88f},
                !onOff ? Vec4{0.84f, 0.50f, 1.0f, 1.0f} : panelBorder, 1.85f);

        drawBtn(L.tsHome,  "INICIO", {0.14f, 0.22f, 0.34f, 0.95f}, accentOrange, 2.0f);
        drawBtn(L.tsClose, "VOLVER", {0.14f, 0.22f, 0.34f, 0.95f}, panelBorder, 2.0f);

        const Vec4 colGold{1.0f, 0.80f, 0.16f, 1.0f};
        const Vec4 colRed{1.0f, 0.24f, 0.34f, 1.0f};
        const Vec4 colPurple{0.78f, 0.40f, 1.0f, 1.0f};

        if (st.trackSelectTab == 0) {
            const Vec4 diffColors[Track::kTrackCount] = {
                accentGreen, accentGreen, accentCyan, accentCyan, colGold,
                colGold, accentOrange, accentOrange, colRed, colPurple
            };

            for (int i = 0; i < Track::kOfficialTrackCount; ++i) {
                const Rect& r = L.tsCards[static_cast<size_t>(i)];
                TrackMeta meta = Track::metaForTrack(i);
                bool active = (!st.trackSelectFromMenu && i == st.trackIndex);
                Vec4 col = diffColors[i];

                ui.drawChamferRect(r.x, r.y, r.w, r.h, 11.0f, active ? Vec4{0.10f, 0.16f, 0.26f, 0.96f} : Vec4{0.06f, 0.10f, 0.17f, 0.92f});
                ui.drawRect(r.x, r.y, 7.0f, r.h, col);
                ui.drawRectOutline(r.x, r.y, r.w, r.h, active ? 3.2f : 1.8f, active ? col : panelBorder);

                ui.drawText(meta.name, r.x + 18.0f, r.y + 14.0f, 2.05f, white, false);

                float badgeW = 112.0f;
                float badgeX = r.x + r.w - badgeW - 14.0f;
                ui.drawChamferRect(badgeX, r.y + 11.0f, badgeW, 24.0f, 5.0f, {col.x * 0.28f, col.y * 0.28f, col.z * 0.28f, 0.96f});
                ui.drawText(meta.difficulty, badgeX + badgeW * 0.5f, r.y + 17.0f, 1.55f, col, true);

                ui.drawText(meta.subtitle, r.x + 18.0f, r.y + 46.0f, 1.50f, {0.74f, 0.83f, 0.94f, 0.94f}, false);

                float pb = st.bestTimePerTrack[static_cast<size_t>(i)];
                int medalTier = st.bestMedalPerTrack[static_cast<size_t>(i)];
                if (pb > 0.0f) {
                    char tb[24], pbLine[64];
                    formatRaceTime(pb, tb, sizeof(tb));
                    const char* mTag = "";
                    Vec4 mCol = accentGreen;
                    if (medalTier == 4)      { mTag = " [AUTOR]";  mCol = accentGreen; }
                    else if (medalTier == 3) { mTag = " [ORO]";    mCol = colGold; }
                    else if (medalTier == 2) { mTag = " [PLATA]";  mCol = {0.82f, 0.88f, 0.96f, 1.0f}; }
                    else if (medalTier == 1) { mTag = " [BRONCE]"; mCol = {0.88f, 0.52f, 0.24f, 1.0f}; }
                    std::snprintf(pbLine, sizeof(pbLine), "MEJOR: %s%s", tb, mTag);
                    ui.drawText(pbLine, r.x + 18.0f, r.y + r.h - 28.0f, 1.65f, mCol, false);
                } else {
                    ui.drawText(active ? "CIRCUITO ACTUAL" : "TOCA PARA CORRER", r.x + 18.0f, r.y + r.h - 28.0f, 1.55f, col, false);
                }
            }

            // Card #10: Gateway to MIS PISTAS & Editor
            const Rect& cr = L.tsCards[static_cast<size_t>(Track::kCustomTrackIdx)];
            ui.drawChamferRect(cr.x, cr.y, cr.w, cr.h, 11.0f, {0.11f, 0.08f, 0.20f, 0.95f});
            ui.drawRect(cr.x, cr.y, 7.0f, cr.h, colPurple);
            ui.drawRectOutline(cr.x, cr.y, cr.w, cr.h, 2.2f, colPurple);
            ui.drawText("10 MIS PISTAS Y EDITOR", cr.x + 18.0f, cr.y + 14.0f, 2.05f, white, false);
            char cSub[64];
            std::snprintf(cSub, sizeof(cSub), "%d PISTAS GUARDADAS - TOCA PARA VER LISTADO", st.savedCustomCount);
            ui.drawText(cSub, cr.x + 18.0f, cr.y + 46.0f, 1.50f, {0.84f, 0.78f, 0.96f, 0.94f}, false);
            ui.drawText("CREA, VALIDA Y GUARDA NUEVOS CIRCUITOS", cr.x + 18.0f, cr.y + cr.h - 28.0f, 1.50f, colPurple, false);
            drawBtn(L.tsEditCustom, "EDITOR", {0.42f, 0.18f, 0.65f, 0.96f}, {0.82f, 0.50f, 1.0f, 1.0f}, 1.85f);
        } else {
            // TAB 1: MIS PISTAS (All user-created & validated circuits + "+ NUEVA PISTA" card!)
            int count = std::clamp(st.savedCustomCount, 0, RaceHudState::kMaxSavedCustomTracks);
            for (int i = 0; i < count; ++i) {
                const Rect& r = L.tsCards[static_cast<size_t>(i)];
                const SavedTrackCardInfo& info = st.savedCustomCards[static_cast<size_t>(i)];
                bool active = (!st.trackSelectFromMenu && st.trackIndex == Track::kCustomTrackIdx && st.activeCustomSlot == i);
                Vec4 col = info.validated ? accentGreen : accentOrange;

                ui.drawChamferRect(r.x, r.y, r.w, r.h, 11.0f, active ? Vec4{0.10f, 0.18f, 0.26f, 0.96f} : Vec4{0.06f, 0.10f, 0.17f, 0.92f});
                ui.drawRect(r.x, r.y, 7.0f, r.h, col);
                ui.drawRectOutline(r.x, r.y, r.w, r.h, active ? 3.2f : 1.8f, active ? col : colPurple);

                ui.drawText(info.name, r.x + 18.0f, r.y + 14.0f, 2.05f, white, false);

                float badgeW = 116.0f;
                float badgeX = r.x + r.w - badgeW - 14.0f;
                ui.drawChamferRect(badgeX, r.y + 11.0f, badgeW, 24.0f, 5.0f, {col.x * 0.28f, col.y * 0.28f, col.z * 0.28f, 0.96f});
                ui.drawText(info.validated ? "VALIDADA" : "BORRADOR", badgeX + badgeW * 0.5f, r.y + 17.0f, 1.50f, col, true);

                char sub[64];
                std::snprintf(sub, sizeof(sub), "%d PIEZAS  -  %s",
                              info.pieceCount, info.isClosed ? "CIRCUITO 3 VUELTAS" : "SPRINT A->B");
                ui.drawText(sub, r.x + 18.0f, r.y + 46.0f, 1.50f, {0.76f, 0.85f, 0.95f, 0.94f}, false);

                if (info.bestTimeSec > 0.0f) {
                    char tb[24], pbLine[64];
                    formatRaceTime(info.bestTimeSec, tb, sizeof(tb));
                    const char* mTag = (info.bestMedal == 4) ? " [AUTOR]" : (info.bestMedal == 3 ? " [ORO]" : "");
                    std::snprintf(pbLine, sizeof(pbLine), "MEJOR: %s%s", tb, mTag);
                    ui.drawText(pbLine, r.x + 18.0f, r.y + r.h - 28.0f, 1.60f, accentGreen, false);
                } else {
                    ui.drawText("TOCA PARA CORRER Y VALIDAR", r.x + 18.0f, r.y + r.h - 28.0f, 1.48f, accentCyan, false);
                }

                drawBtn(L.tsCustomEdit[static_cast<size_t>(i)], "EDITAR", {0.36f, 0.16f, 0.56f, 0.95f}, colPurple, 1.55f);
                drawBtn(L.tsCustomDelete[static_cast<size_t>(i)], "X", {0.42f, 0.10f, 0.12f, 0.94f}, {1.0f, 0.34f, 0.30f, 1.0f}, 1.75f);
            }

            // "+ NUEVA PISTA" card (always visible right after saved slots!)
            int newIdx = std::min(count, Track::kTrackCount - 1);
            const Rect& nr = L.tsCards[static_cast<size_t>(newIdx)];
            ui.drawChamferRect(nr.x, nr.y, nr.w, nr.h, 11.0f, {0.08f, 0.22f, 0.28f, 0.94f});
            ui.drawRect(nr.x, nr.y, 7.0f, nr.h, accentCyan);
            ui.drawRectOutline(nr.x, nr.y, nr.w, nr.h, 2.4f, accentCyan);
            ui.drawText("+ CREAR NUEVA PISTA", nr.x + 20.0f, nr.y + 22.0f, 2.2f, white, false);
            ui.drawText(count < RaceHudState::kMaxSavedCustomTracks
                            ? "ABRE UN LIENZO NUEVO EN EL EDITOR 3D Y GUARDALA AL VALIDAR"
                            : "LIMITE 9 PISTAS - BORRA UNA CON X PARA ANADIR MAS",
                        nr.x + 20.0f, nr.y + 60.0f, 1.45f, accentCyan, false);
        }
        return;
    }

    // ========================================================================
    // RENDER MODE B: TACTILE SNAP LEVEL EDITOR
    // ========================================================================
    if (st.mode == AppMode::Editor) {
        // Top-left info bar
        ui.drawChamferRect(22.0f, 16.0f, 304.0f, 62.0f, 10.0f, panelDark);
        ui.drawRect(22.0f, 16.0f, 5.0f, 62.0f, st.editorIsClosedCircuit ? accentGreen : Vec4{0.78f, 0.40f, 1.0f, 1.0f});
        ui.drawText(st.editorIsClosedCircuit ? "CIRCUITO CERRADO" : "EDITOR DE PISTAS", 36.0f, 24.0f, 2.05f, white, false);

        char edInfo[64];
        const char* statusTag = st.customValidated
            ? "VALIDADA"
            : (st.editorIsClosedCircuit ? "3 VUELTAS" : (st.editorHasFinish ? "SIN VALIDAR" : "ANADE META"));
        Vec4 statusCol = st.customValidated ? accentGreen : (st.editorIsClosedCircuit ? accentGreen : (st.editorHasFinish ? accentCyan : accentOrange));
        std::snprintf(edInfo, sizeof(edInfo), "PIEZAS: %d - %s", st.editorPieceCount, statusTag);
        ui.drawText(edInfo, 36.0f, 52.0f, 1.60f, statusCol, false);

        // Top-right editor action buttons
        drawBtn(L.edUndo,   "DESHACER", {0.14f, 0.20f, 0.30f, 0.90f}, panelBorder, 1.55f);
        drawBtn(L.edClear,  "LIMPIAR",  {0.34f, 0.12f, 0.14f, 0.90f}, {1.0f, 0.35f, 0.30f, 1.0f}, 1.55f);
        drawBtn(L.edImport, "PEGAR",    {0.10f, 0.22f, 0.32f, 0.92f}, accentCyan, 1.55f);
        drawBtn(L.edShare,  "COMPARTIR",{0.24f, 0.14f, 0.38f, 0.94f}, {0.82f, 0.46f, 1.0f, 1.0f}, 1.55f);

        if (st.editorIsClosedCircuit) {
            drawBtn(L.edCircuit, "CERRADO",  {0.08f, 0.44f, 0.24f, 0.96f}, accentGreen, 1.60f);
        } else if (st.editorCanCloseCircuit) {
            drawBtn(L.edCircuit, "CIRCUITO", {0.06f, 0.48f, 0.42f, 0.96f}, accentGreen, 1.60f);
        } else {
            ui.drawChamferRect(L.edCircuit.x, L.edCircuit.y, L.edCircuit.w, L.edCircuit.h, 9.0f, {0.07f, 0.10f, 0.16f, 0.72f});
            ui.drawRectOutline(L.edCircuit.x, L.edCircuit.y, L.edCircuit.w, L.edCircuit.h, 1.8f, {0.35f, 0.42f, 0.52f, 0.55f});
            ui.drawText("CIRCUITO", L.edCircuit.x + L.edCircuit.w * 0.5f, L.edCircuit.y + L.edCircuit.h * 0.5f - 1.55f * 3.5f,
                        1.55f, {0.55f, 0.62f, 0.72f, 0.75f}, true);
        }

        drawBtn(L.edSave,   "GUARDAR",  {0.10f, 0.24f, 0.36f, 0.92f}, accentCyan, 1.55f);
        drawBtn(L.edTest,   "PROBAR >", {0.82f, 0.34f, 0.06f, 0.96f}, accentOrange, 1.75f);
        drawBtn(L.edBack,   "PISTAS",   {0.12f, 0.18f, 0.28f, 0.92f}, panelBorder, 1.60f);

        if (st.editorSaveToastTimer > 0.0f && st.editorToastText) {
            float tw = ui.measureText(st.editorToastText, 2.1f) + 34.0f;
            ui.drawChamferRect(vw * 0.5f - tw * 0.5f, 84.0f, tw, 36.0f, 8.0f, {0.06f, 0.34f, 0.20f, 0.95f});
            ui.drawRectOutline(vw * 0.5f - tw * 0.5f, 84.0f, tw, 36.0f, 2.0f, accentGreen);
            ui.drawText(st.editorToastText, vw * 0.5f, 94.0f, 2.1f, white, true);
        }

        // Left-side 3D Camera Navigation D-Pad (4 arrows for X/Y + Center)
        auto drawArrowBtn = [&](const Rect& r, bool held, int dir) {
            Vec4 bg = held ? Vec4{0.10f, 0.44f, 0.58f, 0.92f} : panelDark;
            Vec4 bd = held ? white : accentCyan;
            ui.drawChamferRect(r.x, r.y, r.w, r.h, 9.0f, bg);
            ui.drawRectOutline(r.x, r.y, r.w, r.h, held ? 2.8f : 1.8f, bd);
            float mx = r.x + r.w * 0.5f;
            float my = r.y + r.h * 0.5f;
            Vec4 tc = held ? white : accentCyan;
            if (dir == 0)      ui.drawTriangle({mx, my - 12.0f}, {mx - 12.0f, my + 9.0f}, {mx + 12.0f, my + 9.0f}, tc);   // Up
            else if (dir == 1) ui.drawTriangle({mx, my + 12.0f}, {mx + 12.0f, my - 9.0f}, {mx - 12.0f, my - 9.0f}, tc);   // Down
            else if (dir == 2) ui.drawTriangle({mx - 12.0f, my}, {mx + 9.0f, my - 12.0f}, {mx + 9.0f, my + 12.0f}, tc);   // Left
            else if (dir == 3) ui.drawTriangle({mx + 12.0f, my}, {mx - 9.0f, my + 12.0f}, {mx - 9.0f, my - 12.0f}, tc);   // Right
        };

        ui.drawText("CAMARA X/Y", L.edCamUp.x + L.edCamUp.w * 0.5f, L.edCamUp.y - 20.0f, 1.4f, {0.75f, 0.92f, 1.0f, 0.85f}, true);
        drawArrowBtn(L.edCamUp,    edUpHeld_,    0);
        drawArrowBtn(L.edCamDown,  edDownHeld_,  1);
        drawArrowBtn(L.edCamLeft,  edLeftHeld_,  2);
        drawArrowBtn(L.edCamRight, edRightHeld_, 3);
        drawBtn(L.edCamCenter, "C", {0.10f, 0.22f, 0.34f, 0.88f}, accentOrange, 2.2f);

        // Right-side 3D Depth (forward/back) + Zoom (+/-) + Full-Track Overview (TODO)
        ui.drawText("PROF", L.edDepthFwd.x + L.edDepthFwd.w * 0.5f, L.edDepthFwd.y - 20.0f, 1.4f, {1.0f, 0.78f, 0.45f, 0.9f}, true);
        ui.drawText("ZOOM", L.edZoomIn.x + L.edZoomIn.w * 0.5f,     L.edZoomIn.y - 20.0f,   1.4f, {0.75f, 0.92f, 1.0f, 0.85f}, true);

        drawBtn(L.edDepthFwd,  "AVZ", edDepthFwdHeld_ ? Vec4{0.72f, 0.32f, 0.08f, 0.95f} : panelDark, accentOrange, 1.85f);
        drawBtn(L.edDepthBack, "RET", edDepthBackHeld_ ? Vec4{0.72f, 0.32f, 0.08f, 0.95f} : panelDark, accentOrange, 1.85f);
        drawBtn(L.edZoomIn,    "+",   edZoomInHeld_ ? Vec4{0.10f, 0.44f, 0.58f, 0.95f} : panelDark, accentCyan, 3.0f);
        drawBtn(L.edZoomOut,   "-",   edZoomOutHeld_ ? Vec4{0.10f, 0.44f, 0.58f, 0.95f} : panelDark, accentCyan, 3.0f);
        drawBtn(L.edOverview,  "VER TODO", {0.08f, 0.24f, 0.34f, 0.90f}, accentGreen, 1.65f);

        ui.drawText("1 DEDO: ROTAR  -  2 DEDOS: ZOOM/MOVER  -  FLECHAS + PROF: CAMARA 3D",
                    vw * 0.5f, L.edPaletteTopY - 22.0f, 1.55f, {0.90f, 0.95f, 1.0f, 0.85f}, true);

        // Bottom 2-row Tactile Piece Palette backdrop
        ui.drawRect(0.0f, L.edPaletteTopY, vw, vh - L.edPaletteTopY, {0.03f, 0.06f, 0.11f, 0.84f});
        ui.drawRect(0.0f, L.edPaletteTopY, vw, 2.5f, accentCyan);

        for (int i = 0; i < kPieceBtnCount; ++i) {
            EditorPieceType pType = kEditorPaletteOrder[i];
            Vec4 bd = panelBorder;
            Vec4 bg{0.08f, 0.13f, 0.22f, 0.95f};
            if (pType == EditorPieceType::Boost || pType == EditorPieceType::Jump) {
                bd = accentOrange; bg = {0.26f, 0.13f, 0.06f, 0.95f};
            } else if (pType == EditorPieceType::Ice || pType == EditorPieceType::Tunnel) {
                bd = accentCyan; bg = {0.06f, 0.20f, 0.28f, 0.95f};
            } else if (pType == EditorPieceType::Loop360 || pType == EditorPieceType::Wallride || pType == EditorPieceType::WallrideLeft) {
                bd = {0.85f, 0.42f, 1.0f, 1.0f}; bg = {0.22f, 0.10f, 0.30f, 0.95f};
            } else if (pType == EditorPieceType::Checkpoint) {
                bd = accentCyan; bg = {0.08f, 0.24f, 0.30f, 0.95f};
            } else if (pType == EditorPieceType::Finish) {
                bd = accentGreen; bg = {0.08f, 0.28f, 0.16f, 0.95f};
            }
            drawBtn(L.edPieces[static_cast<size_t>(i)], editorPieceLabel(pType), bg, bd, 1.85f);
        }
        return;
    }

    // ========================================================================
    // RENDER MODE C: RACING HUD
    // ========================================================================
    // 1. Top-Left: Track Title, CP & FPS + direct PISTAS / EDITOR buttons
    ui.drawChamferRect(32.0f, 18.0f, 326.0f, 64.0f, 10.0f, panelDark);
    ui.drawRect(32.0f, 18.0f, 5.0f, 64.0f, accentOrange);
    ui.drawText(st.trackName, 48.0f, 28.0f, 1.95f, white, false);

    char infoBuf[64];
    if (st.totalLaps > 1) {
        std::snprintf(infoBuf, sizeof(infoBuf), "V %d/%d  CP %d/%d  %d FPS",
                      st.currentLap, st.totalLaps, st.checkpointsPassed, st.checkpointsTotal, static_cast<int>(st.fps + 0.5f));
    } else {
        std::snprintf(infoBuf, sizeof(infoBuf), "CP %d/%d   %d FPS",
                      st.checkpointsPassed, st.checkpointsTotal, static_cast<int>(st.fps + 0.5f));
    }
    ui.drawText(infoBuf, 48.0f, 54.0f, 1.85f, accentCyan, false);

    if (!st.paused && !st.finished) {
        drawBtn(L.btnOpenTracks, "PISTAS", panelDark, accentCyan, 1.9f);
        drawBtn(L.btnOpenEditor, "EDITOR", panelDark, {0.82f, 0.45f, 1.0f, 1.0f}, 1.9f);
    }

    // 2. Top-Center: Millisecond Competitive Timer + Split Banner
    float timerW = 248.0f;
    float timerX = vw * 0.5f - timerW * 0.5f;
    ui.drawChamferRect(timerX, 16.0f, timerW, 68.0f, 12.0f, panelDark);
    ui.drawRect(timerX + 20.0f, 81.0f, timerW - 40.0f, 3.0f, accentCyan);

    char timeBuf[32];
    formatRaceTime(st.finished ? st.finishTimeSec : st.raceTimeSec, timeBuf, sizeof(timeBuf));
    ui.drawText(timeBuf, vw * 0.5f, 26.0f, 4.4f, white, true);

    char goalBuf[48];
    if (st.bestTimeSec > 0.0f) {
        char pbBuf[24];
        formatRaceTime(st.bestTimeSec, pbBuf, sizeof(pbBuf));
        std::snprintf(goalBuf, sizeof(goalBuf), "PB %s", pbBuf);
    } else {
        char auBuf[24];
        formatRaceTime(st.medals.goldSec, auBuf, sizeof(auBuf));
        std::snprintf(goalBuf, sizeof(goalBuf), "ORO %s", auBuf);
    }
    ui.drawText(goalBuf, vw * 0.5f, 62.0f, 1.9f, {0.82f, 0.90f, 0.98f, 0.95f}, true);

    if (st.lapBannerTimer > 0.0f && st.totalLaps > 1) {
        float alpha = saturate(st.lapBannerTimer * 2.0f);
        bool finalLap = (st.currentLap == st.totalLaps);
        Vec4 lapCol = finalLap ? Vec4{1.0f, 0.52f, 0.08f, alpha} : Vec4{0.12f, 0.96f, 0.52f, alpha};
        ui.drawChamferRect(vw * 0.5f - 135.0f, 94.0f, 270.0f, 42.0f, 8.0f, {0.04f, 0.07f, 0.12f, 0.86f * alpha});
        ui.drawRectOutline(vw * 0.5f - 135.0f, 94.0f, 270.0f, 42.0f, 2.0f, lapCol);
        char lapBuf[32];
        if (finalLap) std::snprintf(lapBuf, sizeof(lapBuf), "ULTIMA VUELTA!");
        else          std::snprintf(lapBuf, sizeof(lapBuf), "VUELTA %d / %d", st.currentLap, st.totalLaps);
        ui.drawText(lapBuf, vw * 0.5f, 104.0f, 2.6f, lapCol, true);
    } else if (st.splitBannerTimer > 0.0f) {
        float alpha = saturate(st.splitBannerTimer * 2.0f);
        Vec4 splitCol = st.hasSplitDelta
            ? (st.lastSplitDeltaSec <= 0.0f ? Vec4{0.10f, 0.95f, 0.45f, alpha} : Vec4{1.0f, 0.25f, 0.22f, alpha})
            : Vec4{0.10f, 0.88f, 1.0f, alpha};
        ui.drawChamferRect(vw * 0.5f - 105.0f, 94.0f, 210.0f, 40.0f, 8.0f, {0.04f, 0.07f, 0.12f, 0.82f * alpha});
        char splitBuf[32];
        if (st.hasSplitDelta) std::snprintf(splitBuf, sizeof(splitBuf), "%+.2f S", st.lastSplitDeltaSec);
        else                  std::snprintf(splitBuf, sizeof(splitBuf), "CHECKPOINT %d", st.checkpointsPassed);
        ui.drawText(splitBuf, vw * 0.5f, 105.0f, 2.7f, splitCol, true);
    }

    // 3. Top-Right Utility Controls
    auto drawTopBtn = [&](const Rect& r, const char* label, bool highlight, const Vec4& hiCol) {
        Vec4 bg = highlight ? Vec4{hiCol.x * 0.35f, hiCol.y * 0.35f, hiCol.z * 0.35f, 0.85f} : panelDark;
        ui.drawChamferRect(r.x, r.y, r.w, r.h, 8.0f, bg);
        ui.drawRectOutline(r.x, r.y, r.w, r.h, 2.0f, highlight ? hiCol : panelBorder);
        if (label) ui.drawText(label, r.x + r.w * 0.5f, r.y + r.h * 0.5f - 6.5f, 1.9f, white, true);
    };

    const char* camLabel = (st.cameraMode == 0) ? "CAM 1" : ((st.cameraMode == 1) ? "CAM 2" : "CAPO");
    drawTopBtn(L.btnSteerMode, steerModeLabel(st.steerMode),
               st.steerMode == SteerMode::TiltOnly || st.steerMode == SteerMode::SplitPlusTilt, accentCyan);
    drawTopBtn(L.btnCam, camLabel, false, accentCyan);
    drawTopBtn(L.btnRespawn, "CP", st.offTrack, accentOrange);
    drawTopBtn(L.btnRestart, "RST", false, accentOrange);
    drawTopBtn(L.btnPause, nullptr, st.paused, accentOrange);
    {
        float pmx = L.btnPause.x + L.btnPause.w * 0.5f;
        float pmy = L.btnPause.y + L.btnPause.h * 0.5f;
        ui.drawRect(pmx - 9.0f, pmy - 10.0f, 6.0f, 20.0f, white);
        ui.drawRect(pmx + 3.0f, pmy - 10.0f, 6.0f, 20.0f, white);
    }

    // 4. Bottom-Center Speedometer + Touch Pads
    if (!st.finished && !st.paused) {
        float clusterW = 264.0f;
        float clusterH = 98.0f;
        float cx = vw * 0.5f - clusterW * 0.5f;
        float cy = vh - 24.0f - clusterH;

        ui.drawChamferRect(cx, cy, clusterW, clusterH, 12.0f, panelDark);

        int totalBars = 18;
        float barGap = 4.0f;
        float barAreaW = clusterW - 28.0f;
        float barW = (barAreaW - barGap * (totalBars - 1)) / totalBars;
        int activeBars = static_cast<int>(st.rpmNorm * totalBars + 0.5f);
        for (int i = 0; i < totalBars; ++i) {
            float bx = cx + 14.0f + i * (barW + barGap);
            Vec4 bCol{0.18f, 0.24f, 0.34f, 0.65f};
            if (i < activeBars) {
                if (i >= 14) bCol = {1.0f, 0.18f, 0.14f, 1.0f};
                else if (i >= 10) bCol = {1.0f, 0.65f, 0.08f, 1.0f};
                else bCol = accentCyan;
            }
            ui.drawRect(bx, cy + 12.0f, barW, 11.0f, bCol);
        }

        char spdBuf[16];
        std::snprintf(spdBuf, sizeof(spdBuf), "%3d", static_cast<int>(st.speedKmh + 0.5f));
        ui.drawText(spdBuf, cx + 88.0f, cy + 34.0f, 6.0f, st.boosting ? accentOrange : white, true);
        ui.drawText("KM/H", cx + 178.0f, cy + 62.0f, 1.9f, {0.70f, 0.80f, 0.92f, 0.9f}, true);

        ui.drawChamferRect(cx + 216.0f, cy + 34.0f, 36.0f, 46.0f, 6.0f, {0.10f, 0.16f, 0.26f, 0.95f});
        char gearBuf[8];
        std::snprintf(gearBuf, sizeof(gearBuf), "%d", st.gear);
        ui.drawText(gearBuf, cx + 234.0f, cy + 44.0f, 4.0f, accentOrange, true);

        bool tiltEnabled = (st.steerMode == SteerMode::TiltOnly || st.steerMode == SteerMode::SplitPlusTilt);
        if (tiltEnabled) {
            float gw = 220.0f;
            float gh = 14.0f;
            float gx = vw * 0.5f - gw * 0.5f;
            float gy = cy - 22.0f;
            ui.drawChamferRect(gx, gy, gw, gh, 4.0f, {0.05f, 0.08f, 0.14f, 0.78f});
            ui.drawRect(vw * 0.5f - 1.5f, gy - 2.0f, 3.0f, gh + 4.0f, {0.85f, 0.90f, 0.96f, 0.85f});
            float steerClamped = clampf(st.activeSteer, -1.0f, 1.0f);
            float fillW = std::fabs(steerClamped) * (gw * 0.48f);
            float fillX = (steerClamped >= 0.0f) ? (vw * 0.5f) : (vw * 0.5f - fillW);
            ui.drawRect(fillX, gy + 2.0f, fillW, gh - 4.0f, accentCyan);
        }

        const char* statusText = nullptr;
        Vec4 statusCol = accentCyan;
        if (st.offTrack)      { statusText = "FUERA DE PISTA - PULSA CP"; statusCol = {1.0f, 0.30f, 0.18f, 1.0f}; }
        else if (st.boosting) { statusText = "TURBO!";                    statusCol = accentOrange; }
        else if (st.drifting) { statusText = "DRIFT";                     statusCol = {1.0f, 0.82f, 0.14f, 1.0f}; }
        else if (st.onIce)    { statusText = "HIELO";                     statusCol = {0.45f, 0.92f, 1.0f, 1.0f}; }

        if (statusText) {
            float statusY = tiltEnabled ? (cy - 58.0f) : (cy - 38.0f);
            float pw = ui.measureText(statusText, 2.2f) + 28.0f;
            ui.drawChamferRect(vw * 0.5f - pw * 0.5f, statusY, pw, 30.0f, 6.0f, {0.04f, 0.07f, 0.12f, 0.82f});
            ui.drawText(statusText, vw * 0.5f, statusY + 8.0f, 2.2f, statusCol, true);
        }

        auto drawDrivePad = [&](const Rect& r, bool pressed, const Vec4& accent, const char* label, int arrowDir) {
            if (r.w <= 1.0f || r.h <= 1.0f) return;
            Vec4 bg = pressed
                ? Vec4{accent.x * 0.45f, accent.y * 0.45f, accent.z * 0.45f, 0.78f}
                : Vec4{0.05f, 0.08f, 0.14f, 0.52f};
            Vec4 bd = pressed ? accent : Vec4{accent.x, accent.y, accent.z, 0.62f};
            ui.drawChamferRect(r.x, r.y, r.w, r.h, 16.0f, bg);
            ui.drawRectOutline(r.x, r.y, r.w, r.h, pressed ? 4.0f : 2.5f, bd);

            float mx = r.x + r.w * 0.5f;
            float my = r.y + r.h * 0.5f;
            if (arrowDir < 0) {
                ui.drawTriangle({mx - 26.0f, my}, {mx + 18.0f, my - 28.0f}, {mx + 18.0f, my + 28.0f}, pressed ? white : accent);
            } else if (arrowDir > 0) {
                ui.drawTriangle({mx + 26.0f, my}, {mx - 18.0f, my + 28.0f}, {mx - 18.0f, my - 28.0f}, pressed ? white : accent);
            } else if (label) {
                float sc = (r.h < 95.0f) ? 2.4f : 2.8f;
                ui.drawText(label, mx, my - sc * 3.5f, sc, pressed ? white : accent, true);
            }
        };

        drawDrivePad(L.btnLeft,  leftHeld_,  accentCyan,   nullptr, -1);
        drawDrivePad(L.btnRight, rightHeld_, accentCyan,   nullptr, +1);
        drawDrivePad(L.btnBrake, brakeHeld_, {1.0f, 0.24f, 0.20f, 1.0f}, "FRENO", 0);
        if (L.hasBrakeAlt) {
            drawDrivePad(L.btnBrakeAlt, brakeHeld_, {1.0f, 0.24f, 0.20f, 1.0f}, "FRENO", 0);
        }
        drawDrivePad(L.btnGas,   gasHeld_ || st.autoGas,
                     st.autoGas ? accentGreen : accentOrange,
                     st.autoGas ? "AUTO" : "GAS", 0);
    }

    // 5. Pause Overlay
    if (st.paused && !st.finished) {
        ui.drawRect(0, 0, vw, vh, {0.02f, 0.04f, 0.09f, 0.64f});
        float cardW = 600.0f;
        float cardH = 548.0f;
        float cx = vw * 0.5f - cardW * 0.5f;
        float cy = vh * 0.5f - cardH * 0.5f;

        ui.drawChamferRect(cx, cy, cardW, cardH, 18.0f, {0.06f, 0.10f, 0.18f, 0.95f});
        ui.drawRectOutline(cx, cy, cardW, cardH, 3.0f, accentCyan);

        ui.drawText("PAUSA", vw * 0.5f, cy + 16.0f, 3.6f, white, true);
        char subBuf[64];
        char tBuf[24];
        formatRaceTime(st.raceTimeSec, tBuf, sizeof(tBuf));
        std::snprintf(subBuf, sizeof(subBuf), "%s   %s", st.trackName, tBuf);
        ui.drawText(subBuf, vw * 0.5f, cy + 54.0f, 1.8f, accentCyan, true);

        drawBtn(L.pResume,  "REANUDAR",   {0.08f, 0.56f, 0.72f, 0.95f}, accentCyan, 2.35f);
        drawBtn(L.pRestart, "REINICIAR",  {0.72f, 0.28f, 0.06f, 0.92f}, accentOrange, 1.9f);
        drawBtn(L.pRespawn, "CHECKPOINT", {0.14f, 0.22f, 0.34f, 0.92f}, panelBorder, 1.9f);

        ui.drawText("CIRCUITO, FANTASMA Y GARAJE", vw * 0.5f, cy + 192.0f, 1.6f, {0.72f, 0.80f, 0.92f, 0.9f}, true);

        char audBuf[32], sBuf[32], aBuf[32], cBuf[32], qBuf[32], gBuf[32], lBuf[40];
        std::snprintf(audBuf, sizeof(audBuf), "SONIDO: %s", st.audioMuted ? "OFF" : "ON");
        std::snprintf(sBuf, sizeof(sBuf), "DIR: %s", steerModeLabel(st.steerMode));
        std::snprintf(aBuf, sizeof(aBuf), "GAS: %s", st.autoGas ? "AUTO" : "MANUAL");
        std::snprintf(cBuf, sizeof(cBuf), "CAM: %s", camLabel);
        std::snprintf(qBuf, sizeof(qBuf), "GRAF: %s", qualityPresetName(st.quality));
        std::snprintf(gBuf, sizeof(gBuf), "FANTASMA: %s", st.ghostEnabled ? "ON" : "OFF");
        const CarLivery& liv = CarVisuals::livery(st.liveryIndex);
        std::snprintf(lBuf, sizeof(lBuf), "COLOR: %s", liv.name);

        drawBtn(L.pTrack,   "ELEGIR PISTA", {0.18f, 0.16f, 0.32f, 0.95f}, accentOrange, 1.8f);
        drawBtn(L.pAudio,   audBuf, {0.10f, 0.16f, 0.26f, 0.95f}, st.audioMuted ? Vec4{0.6f, 0.3f, 0.3f, 1.0f} : accentGreen, 1.8f);
        drawBtn(L.pSteer,   sBuf,   {0.10f, 0.16f, 0.26f, 0.95f}, accentCyan, 1.8f);
        drawBtn(L.pAuto,    aBuf,   {0.10f, 0.16f, 0.26f, 0.95f}, st.autoGas ? accentGreen : panelBorder, 1.8f);
        drawBtn(L.pCam,     cBuf,   {0.10f, 0.16f, 0.26f, 0.95f}, panelBorder, 1.8f);
        drawBtn(L.pQuality, qBuf,   {0.10f, 0.16f, 0.26f, 0.95f}, panelBorder, 1.8f);
        drawBtn(L.pGhost,   gBuf,   {0.08f, 0.20f, 0.28f, 0.95f}, st.ghostEnabled ? accentCyan : panelBorder, 1.8f);
        drawBtn(L.pLivery,  lBuf,   {liv.baseColor.x * 0.32f, liv.baseColor.y * 0.32f, liv.baseColor.z * 0.32f, 0.95f}, liv.baseColor, 1.65f);

        // Progression readout: total medals & next livery unlock
        int nextUnlock = -1;
        for (int li = 0; li < CarVisuals::kLiveryCount; ++li) {
            if (CarVisuals::livery(li).medalsRequired > st.totalMedalPoints) {
                nextUnlock = CarVisuals::livery(li).medalsRequired;
                break;
            }
        }
        char progBuf[72];
        if (nextUnlock > 0) {
            std::snprintf(progBuf, sizeof(progBuf), "PUNTOS MEDALLA: %d  -  PROX. COLOR A LOS %d", st.totalMedalPoints, nextUnlock);
        } else {
            std::snprintf(progBuf, sizeof(progBuf), "PUNTOS MEDALLA: %d  -  TODOS LOS COLORES DESBLOQUEADOS!", st.totalMedalPoints);
        }
        ui.drawText(progBuf, vw * 0.5f, cy + 432.0f, 1.6f, {0.82f, 0.90f, 1.0f, 0.92f}, true);

        drawBtn(L.pHome, "MENU INICIO", {0.10f, 0.24f, 0.36f, 0.94f}, accentCyan, 1.95f);
        drawBtn(L.pExit, "SALIR", {0.42f, 0.09f, 0.10f, 0.94f}, {1.0f, 0.28f, 0.24f, 1.0f}, 1.95f);
    }

    // 6. Finish Overlay
    if (st.finished) {
        ui.drawRect(0, 0, vw, vh, {0.02f, 0.04f, 0.09f, 0.58f});
        float cardW = 580.0f;
        float cardH = 382.0f;
        float cx = vw * 0.5f - cardW * 0.5f;
        float cy = vh * 0.5f - cardH * 0.5f;

        ui.drawChamferRect(cx, cy, cardW, cardH, 18.0f, {0.06f, 0.10f, 0.18f, 0.95f});
        ui.drawRectOutline(cx, cy, cardW, cardH, 3.0f, accentCyan);

        Vec4 medalCol;
        const char* medalTxt = medalNameForTime(st.finishTimeSec, st.medals, medalCol);
        ui.drawText("META COMPLETADA!", vw * 0.5f, cy + 24.0f, 3.5f, accentCyan, true);
        ui.drawText(medalTxt, vw * 0.5f, cy + 66.0f, 3.1f, medalCol, true);

        char finBuf[32];
        formatRaceTime(st.finishTimeSec, finBuf, sizeof(finBuf));
        ui.drawText(finBuf, vw * 0.5f, cy + 114.0f, 6.2f, white, true);

        char targetsBuf[96];
        std::snprintf(targetsBuf, sizeof(targetsBuf), "AUTOR %.2f  ORO %.2f  PLATA %.2f",
                      st.medals.authorSec, st.medals.goldSec, st.medals.silverSec);
        ui.drawText(targetsBuf, vw * 0.5f, cy + 186.0f, 1.95f, {0.76f, 0.84f, 0.94f, 0.95f}, true);

        if (st.justValidatedCustom) {
            ui.drawText("VALIDADA Y GUARDADA EN MIS PISTAS!", vw * 0.5f, cy + 216.0f, 2.0f, accentGreen, true);
        } else if (st.bestTimeSec > 0.0f) {
            char pbBuf[48];
            char pbTime[24];
            formatRaceTime(st.bestTimeSec, pbTime, sizeof(pbTime));
            std::snprintf(pbBuf, sizeof(pbBuf), "MEJOR TIEMPO: %s", pbTime);
            ui.drawText(pbBuf, vw * 0.5f, cy + 216.0f, 2.2f, accentGreen, true);
        }

        bool canNext = st.campaignMode && (st.trackIndex < Track::kOfficialTrackCount - 1);
        if (canNext) {
            drawBtn(L.btnFinishNext,   "SIGUIENTE >", {0.08f, 0.56f, 0.30f, 0.96f}, accentGreen, 2.0f);
            drawBtn(L.btnFinishRetry,  "REPETIR",     {0.78f, 0.32f, 0.06f, 0.95f}, accentOrange, 1.85f);
            drawBtn(L.btnFinishTracks, "PISTAS",      {0.08f, 0.46f, 0.68f, 0.95f}, accentCyan, 1.85f);
            drawBtn(L.btnFinishHome,   "INICIO",      {0.18f, 0.24f, 0.36f, 0.94f}, panelBorder, 1.85f);
        } else {
            Rect rRetry{cx + 28.0f, cy + cardH - 80.0f, 186.0f, 58.0f};
            Rect rTracks{cx + 226.0f, cy + cardH - 80.0f, 174.0f, 58.0f};
            Rect rHome{cx + 412.0f, cy + cardH - 80.0f, 140.0f, 58.0f};
            // Match hit boxes cleanly when canNext is false!
            drawBtn(L.btnFinishRetry,  "REPETIR", {0.78f, 0.32f, 0.06f, 0.95f}, accentOrange, 1.85f);
            drawBtn(L.btnFinishTracks, "PISTAS",  {0.08f, 0.46f, 0.68f, 0.95f}, accentCyan, 1.85f);
            drawBtn(L.btnFinishHome,   "INICIO",  {0.18f, 0.24f, 0.36f, 0.94f}, panelBorder, 1.85f);
            (void)rRetry; (void)rTracks; (void)rHome;
        }
    }
}

} // namespace sp
