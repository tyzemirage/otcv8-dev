/*
 * Copyright (c) 2010-2017 OTClient <https://github.com/edubart/otclient>
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */

#include "outfit.h"
#include "ethedoraura.h"
#include "game.h"
#include "spritemanager.h"

#include <framework/graphics/painter.h>
#include <framework/graphics/drawcache.h>
#include <framework/graphics/drawqueue.h>
#include <framework/graphics/atlas.h>
#include <framework/graphics/texturemanager.h>
#include <framework/graphics/image.h>
#include <framework/graphics/framebuffermanager.h>
#include <framework/graphics/shadermanager.h>

Outfit::Outfit()
{
    m_category = ThingCategoryCreature;
    m_id = 128;
    m_auxId = 0;
    resetClothes();
}

void Outfit::draw(Point dest, Otc::Direction direction, uint walkAnimationPhase, bool animate, LightView* lightView, bool ui)
{
    // direction correction
    if (m_category != ThingCategoryCreature)
        direction = Otc::North;
    else if (direction == Otc::NorthEast || direction == Otc::SouthEast)
        direction = Otc::East;
    else if (direction == Otc::NorthWest || direction == Otc::SouthWest)
        direction = Otc::West;

    Point wingDest = dest;
    if (g_game.getFeature(Otc::GameWingOffset) && m_wings)
        dest -= Point(6, 6) * g_sprites.getOffsetFactor();

    auto type = g_things.rawGetThingType(m_category == ThingCategoryCreature ? m_id : m_auxId, m_category);
    if (!type) return;

    if (g_game.getFeature(Otc::GameCenteredOutfits)) {
        dest.x += ((type->getWidth() - 1) * (g_sprites.spriteSize() / 2));
    }

    int animationPhase = walkAnimationPhase;

    auto wingBounce = [&] {
        int maxoffset = 4;
        uint floatingTicks = 8;
        uint tick = (g_clock.millis() % (1000)) / (1000 / floatingTicks);
        int offset = 0;
        if (walkAnimationPhase > 0) {
            auto idleAnimator = type->getIdleAnimator();
            if (idleAnimator) {
                animationPhase = idleAnimator->getPhase();
            } else {
                animationPhase = 0;
            }
        }
        offset = tick <= floatingTicks / 2 ? tick * (maxoffset / (floatingTicks / 2)) : (2 * maxoffset) - tick * (maxoffset / (floatingTicks / 2));
        dest -= Point(offset, offset) * g_sprites.getOffsetFactor();
        wingDest -= Point(offset, offset) * g_sprites.getOffsetFactor();
    };

    if (animate && m_category == ThingCategoryCreature) {
        auto idleAnimator = type->getIdleAnimator();
        if (idleAnimator && !ui) {
            if (walkAnimationPhase > 0) {
                animationPhase += idleAnimator->getAnimationPhases() - 1;
            } else {
                animationPhase = idleAnimator->getPhase();
            }
        } else if (type->isAnimateAlways() || ui) {
            int phases = type->getAnimator() ? type->getAnimator()->getAnimationPhases() : type->getAnimationPhases();
            if (ui && phases < 4) {
                phases = 2; // old protocols with 2 frames walk animation
            }
            int ticksPerFrame = !g_game.getFeature(Otc::GameEnhancedAnimations) ? 333 : (1000 / phases);
            animationPhase = (g_clock.millis() % (ticksPerFrame * phases)) / ticksPerFrame;
            if (idleAnimator && ui) {
                animationPhase += idleAnimator->getAnimationPhases() - 1;
            }
            if (!type->isAnimateAlways() && ui) {
                animationPhase += 1;
            }
        }
        if (g_game.getFeature(Otc::GameWingOffset) && m_wings) {
            wingBounce();
        }
    } else if (animate) {
        int animationPhases = type->getAnimationPhases();
        int animateTicks = g_game.getFeature(Otc::GameEnhancedAnimations) ? Otc::ITEM_TICKS_PER_FRAME_FAST : Otc::ITEM_TICKS_PER_FRAME;

        if (m_category == ThingCategoryEffect) {
            animationPhases = std::max<int>(1, animationPhases - 2);
            animateTicks = g_game.getFeature(Otc::GameEnhancedAnimations) ? Otc::INVISIBLE_TICKS_PER_FRAME_FAST : Otc::INVISIBLE_TICKS_PER_FRAME;
        }

        if (animationPhases > 1)
            animationPhase = (g_clock.millis() % (animateTicks * animationPhases)) / animateTicks;
        if (m_category == ThingCategoryEffect)
            animationPhase = std::min<int>(animationPhase + 1, animationPhases);
    }

    int zPattern = m_mount > 0 ? std::min<int>(1, type->getNumPatternZ() - 1) : 0;
    auto drawMount = [&] {
        if (zPattern > 0) {
            int mountAnimationPhase = walkAnimationPhase;
            auto mountType = g_things.rawGetThingType(m_mount, ThingCategoryCreature);
            auto idleAnimator = mountType->getIdleAnimator();
            if (idleAnimator && animate) {
                if (walkAnimationPhase > 0) {
                    mountAnimationPhase += idleAnimator->getAnimationPhases() - 1;
                } else {
                    mountAnimationPhase = idleAnimator->getPhase();
                }
            }
            else if (ui && animate) {
                int phases = mountType->getAnimator() ? mountType->getAnimator()->getAnimationPhases() : mountType->getAnimationPhases();
                int ticksPerFrame = 1000 / phases;
                mountAnimationPhase = (g_clock.millis() % (ticksPerFrame * phases)) / ticksPerFrame;
                if (!mountType->isAnimateAlways()) {
                    mountAnimationPhase += 1;
                }
            }
            if (m_wings && g_game.getFeature(Otc::GameWingOffset)) {
                if (idleAnimator) {
                    mountAnimationPhase = idleAnimator->getPhase();
                }
                else {
                    mountAnimationPhase = 0;
                }
            }

            dest -= mountType->getDisplacement() * g_sprites.getOffsetFactor();
            mountType->draw(dest, 0, direction, 0, 0, mountAnimationPhase, Color::white, lightView);
            dest += type->getDisplacement() * g_sprites.getOffsetFactor();
        }
    };

    auto drawWings = [&] {
        int wingAnimationPhase = walkAnimationPhase;
        auto wingsType = g_things.rawGetThingType(m_wings, ThingCategoryCreature);
        int wingsZPattern = m_mount > 0 ? std::min<int>(1, wingsType->getNumPatternZ() - 1) : 0;
        auto idleAnimator = wingsType->getIdleAnimator();
        if (animate) {
            if (idleAnimator) {
                if (walkAnimationPhase > 0) {
                    wingAnimationPhase += idleAnimator->getAnimationPhases() - 1;
                }                 else {
                    wingAnimationPhase = idleAnimator->getPhase();
                }
            } else if (wingsType->isAnimateAlways()) {
                int phases = wingsType->getAnimator() ? wingsType->getAnimator()->getAnimationPhases() : wingsType->getAnimationPhases();
                int ticksPerFrame = 1000 / phases;
                wingAnimationPhase = (g_clock.millis() % (ticksPerFrame * phases)) / ticksPerFrame;
            }
        }
        wingsType->draw(wingDest, 0, direction, 0, wingsZPattern, wingAnimationPhase, Color::white, lightView);
    };

    Point auraDest = dest;
    auto drawAura = [&] {
        int auraAnimationPhase = 0;
        auto auraType = g_things.rawGetThingType(m_aura, ThingCategoryCreature);
        int auraZPattern = m_mount > 0 ? std::min<int>(1, auraType->getNumPatternZ() - 1) : 0;
        auto auraAnimator = auraType->getAnimator();
        if (animate) {
            if (auraType->isAnimateAlways()) {
                int phases = auraType->getAnimator() ? auraType->getAnimator()->getAnimationPhases() : auraType->getAnimationPhases();
                int ticksPerFrame = 1000 / phases;
                auraAnimationPhase = (g_clock.millis() % (ticksPerFrame * phases)) / ticksPerFrame;
            }
            else if (auraAnimator) {
                auraAnimationPhase = auraAnimator->getPhase();
            }
            else {
                auraAnimationPhase = (stdext::millis() / 75) % auraType->getAnimationPhases();
            }
        }
        auraType->draw(auraDest, 0, direction, 0, auraZPattern, auraAnimationPhase, Color::white, lightView);
    };

    Point topAuraDest = dest;
    auto drawTopAura = [&] {
        int auraAnimationPhase = 0;
        auto auraType = g_things.rawGetThingType(m_aura, ThingCategoryCreature);
        auto auraAnimator = auraType->getAnimator();
        if (animate) {
            if (auraType->isAnimateAlways()) {
                int phases = auraType->getAnimator() ? auraType->getAnimator()->getAnimationPhases() : auraType->getAnimationPhases();
                int ticksPerFrame = 1000 / phases;
                auraAnimationPhase = (g_clock.millis() % (ticksPerFrame * phases)) / ticksPerFrame;
            }
            else if (auraAnimator) {
                auraAnimationPhase = auraAnimator->getPhase();
            }
            else {
                auraAnimationPhase = (stdext::millis() / 75) % auraType->getAnimationPhases();
            }
        }
        auraType->draw(topAuraDest, 1, direction, 0, 0, auraAnimationPhase, Color::white, lightView);
    };

    if (m_aura && g_game.getFeature(Otc::GameBigAurasCenter)) {
        auto auraType = g_things.rawGetThingType(m_aura, ThingCategoryCreature);
        int auraHeight = auraType->getHeight();
        int auraWidth = auraType->getWidth();
        if (auraHeight > 1 || auraWidth > 1) {
            Point offset = Point (auraWidth > 1 ? (auraWidth - 1) * 16 : 0, auraHeight > 1 ? (auraHeight - 1) * 16 : 0);
            topAuraDest += offset * g_sprites.getOffsetFactor();
            auraDest += offset * g_sprites.getOffsetFactor();
        }
    }

    if (m_aura && (!g_game.getFeature(Otc::GameDrawAuraOnTop) or g_game.getFeature(Otc::GameAuraFrontAndBack)) ) {
        drawAura();
    }
  
    if (m_glow && m_category == ThingCategoryCreature)
        drawGlow(dest, direction, zPattern, animationPhase);

    drawMount();

    if (m_wings && (direction == Otc::South || direction == Otc::East)) {
        auto wingsType = g_things.rawGetThingType(m_wings, ThingCategoryCreature);
        if (wingsType) {
            if (type->hasBones() && wingsType->hasBones()) {
                auto outfitBones = type->getBones(direction);
                auto outfitWidth = type->getWidth();
                auto wingsWidth = wingsType->getWidth();
                int bonusOffset = std::abs(wingsWidth - outfitWidth) * 32;
                auto wingsBones = wingsType->getBones(direction);
                auto boneOffset = Point((outfitBones.x - wingsBones.x) + bonusOffset, (outfitBones.y - wingsBones.y) + bonusOffset);

                if (m_mount > 0) {
                    if (direction == Otc::South) {
                        boneOffset.x -= 7;
                        boneOffset.y -= 17;
                    }
                    else if (direction == Otc::East) {
                        boneOffset.x -= 18;
                        boneOffset.y -= 7;
                    }
                }

                if (g_game.getFeature(Otc::GameWingOffset) && m_wings)
                    boneOffset -= Point(6, 6);

                wingDest = dest + boneOffset * g_sprites.getOffsetFactor();
            }
        }
        if (g_game.getFeature(Otc::GameWingOffset) && zPattern > 0) {
            if (direction == Otc::East)
                wingDest -= Point(6, 2) * g_sprites.getOffsetFactor();
            else
                wingDest -= Point(0, 6) * g_sprites.getOffsetFactor();
        }
        drawWings();
    }

    Point center;
    for (int yPattern = 0; yPattern < type->getNumPatternY(); yPattern++) {
        if (yPattern > 0 && !(getAddons() & (1 << (yPattern - 1)))) {
            continue;
        }

        if (type->getLayers() <= 1) {
            if (!m_shader.empty()) {
                std::shared_ptr<DrawOutfitParams> outfitParams = type->drawOutfit(dest, 0, direction, yPattern, zPattern, animationPhase, Color::white, lightView);
                if (!outfitParams)
                    continue;
                if (yPattern == 0)
                    center = outfitParams->dest.center();
                DrawQueueItemTexturedRect* outfit = new DrawQueueItemOutfitWithShader(outfitParams->dest, outfitParams->texture, outfitParams->src, outfitParams->offset, center, 0, m_shader, m_center);
                g_drawQueue->add(outfit);
                continue;
            }
            type->draw(dest, 0, direction, yPattern, zPattern, animationPhase, Color::white, lightView);
            continue;
        }

        uint32_t colors = m_head + (m_body << 8) + (m_legs << 16) + (m_feet << 24);
        std::shared_ptr<DrawOutfitParams> outfitParams = type->drawOutfit(dest, 1, direction, yPattern, zPattern, animationPhase, Color::white, lightView);
        if (!outfitParams)
            continue;

        DrawQueueItemTexturedRect* outfit = nullptr;
        if (m_shader.empty())
            outfit = new DrawQueueItemOutfit(outfitParams->dest, outfitParams->texture, outfitParams->src, outfitParams->offset, colors, outfitParams->color, m_center);
        else {
            if (yPattern == 0)
                center = outfitParams->dest.center();
            outfit = new DrawQueueItemOutfitWithShader(outfitParams->dest, outfitParams->texture, outfitParams->src, outfitParams->offset, center, colors, m_shader, m_center);
        }
        g_drawQueue->add(outfit);
    }

    if (m_wings && (direction == Otc::North || direction == Otc::West)) {
        auto wingsType = g_things.rawGetThingType(m_wings, ThingCategoryCreature);
        if (wingsType) {
            if (type->hasBones() && wingsType->hasBones()) {
                auto outfitBones = type->getBones(direction);
                auto outfitWidth = type->getWidth();
                auto wingsWidth = wingsType->getWidth();
                int bonusOffset = std::abs(wingsWidth - outfitWidth) * 32;
                auto wingsBones = wingsType->getBones(direction);
                auto boneOffset = Point((outfitBones.x - wingsBones.x) + bonusOffset, (outfitBones.y - wingsBones.y) + bonusOffset);

                if (m_mount > 0) {
                    if (direction == Otc::North) {
                        boneOffset.x -= 11;
                        boneOffset.y -= 9;
                    }
                    else if (direction == Otc::West) {
                        boneOffset.x -= 9;
                        boneOffset.y -= 11;
                    }
                }

                if (g_game.getFeature(Otc::GameWingOffset) && m_wings)
                    boneOffset -= Point(6, 6);

                wingDest = dest + boneOffset * g_sprites.getOffsetFactor();
            }
        }
        if (g_game.getFeature(Otc::GameWingOffset) && zPattern > 0)
            wingDest += Point(4, 6);

        drawWings();
    }
    
    if (m_aura && (g_game.getFeature(Otc::GameDrawAuraOnTop) || g_game.getFeature(Otc::GameAuraFrontAndBack))) {
        if (g_game.getFeature(Otc::GameAuraFrontAndBack)){
            if (zPattern > 0) {
                if (direction == Otc::East)
                    topAuraDest -= Point(12, 6) * g_sprites.getOffsetFactor();
                else if (direction == Otc::South)
                    topAuraDest -= Point(1, 12) * g_sprites.getOffsetFactor();
                else
                    topAuraDest -= Point(4, 6) * g_sprites.getOffsetFactor();
            }
            drawTopAura();
        }
        else {
            drawAura();
        }
    }
}

void Outfit::draw(const Rect& dest, Otc::Direction direction, uint animationPhase, bool animate, bool ui, bool oldScaling)
{
    int size = g_drawQueue->size();
    draw(Point(0, 0), direction, animationPhase, animate, nullptr, ui);
    g_drawQueue->correctOutfit(dest, size, oldScaling);
}

// Ethedor (22/12/2026): aura da loja. As texturas prontas ficam guardadas (roupa + addons + direcao + quadro + cor).
static std::unordered_map<std::string, TexturePtr> s_glowCache;
static std::vector<std::pair<Rect, TexturePtr>> s_glowFloor; // brilhos ja desenhados no andar atual do mapa
static bool s_glowFloorOn = false;

void Outfit::beginGlowFloor()
{
    s_glowFloor.clear();
    s_glowFloorOn = true;
}

void Outfit::endGlowFloor()
{
    s_glowFloor.clear();
    s_glowFloorOn = false;
}

void Outfit::redrawGlow(const Rect& tileRect)
{
    for (const auto& glow : s_glowFloor) {
        const Rect& r = glow.first;
        const int x1 = std::max<int>(r.left(), tileRect.left()), y1 = std::max<int>(r.top(), tileRect.top());
        const int x2 = std::min<int>(r.left() + r.width(), tileRect.left() + tileRect.width());
        const int y2 = std::min<int>(r.top() + r.height(), tileRect.top() + tileRect.height());
        if (x2 <= x1 || y2 <= y1)
            continue;
        const Size size(x2 - x1, y2 - y1);
        g_drawQueue->addTexturedRect(Rect(Point(x1, y1), size), glow.second, Rect(Point(x1 - r.left(), y1 - r.top()), size));
    }
}

void Outfit::clearGlowCache()
{
    s_glowCache.clear();
}

void Outfit::drawGlow(const Point& dest, Otc::Direction direction, int zPattern, int animationPhase)
{
    auto type = g_things.rawGetThingType(m_id, ThingCategoryCreature);
    const int spriteSize = g_sprites.spriteSize();
    if (!type || spriteSize != 32)
        return;

    // parado: a silhueta junta todos os quadros da animacao; andando: a do proprio quadro
    auto idleAnimator = type->getIdleAnimator();
    const int idlePhases = idleAnimator ? std::max<int>(1, idleAnimator->getAnimationPhases()) : 1;
    const int phase = animationPhase < idlePhases ? 0 : animationPhase;
    const int frame = (int)((g_clock.millis() / EthedorAura::FRAME_MS) % EthedorAura::FRAMES);
    // Domador/Domadora de Morcego: o morcego (addon 1) voa em volta e fica fora da aura
    const int addons = (m_id == 144 || m_id == 145) ? (m_addons & ~1) : m_addons;

    const Size size = type->getSize() * spriteSize + Size(2 * EthedorAura::MARGIN, 2 * EthedorAura::MARGIN);
    const std::string key = stdext::format("%d.%d.%d.%d.%d.%d.%d.%d.%d.%d.%d.%d", m_id, addons, (int)direction, zPattern, phase, frame, (int)m_glowOuter.r(), (int)m_glowOuter.g(), (int)m_glowOuter.b(), (int)m_glowInner.r(), (int)m_glowInner.g(), (int)m_glowInner.b());
    auto it = s_glowCache.find(key);
    if (it == s_glowCache.end()) {
        if (s_glowCache.size() >= 600)
            s_glowCache.clear();
        const int w = size.width(), h = size.height();
        const Point at(EthedorAura::MARGIN, EthedorAura::MARGIN);
        EthedorAura::Mask still(w * h, 0), body(w * h, 0);
        for (int y = 0; y < type->getNumPatternY(); ++y) {
            if (y > 0 && !(addons & (1 << (y - 1))))
                continue;
            for (int p = 0; p < idlePhases; ++p)
                type->addPixelsToMask(still, w, at, direction, y, zPattern, p);
            if (phase != 0)
                type->addPixelsToMask(body, w, at, direction, y, zPattern, phase);
        }
        const EthedorAura::Rgb outer = { m_glowOuter.r(), m_glowOuter.g(), m_glowOuter.b() }, inner = { m_glowInner.r(), m_glowInner.g(), m_glowInner.b() };
        std::vector<uint8_t> pixels = EthedorAura::build(phase != 0 ? body : still, still, w, h, frame, outer, inner);
        TexturePtr texture(new Texture(ImagePtr(new Image(size, 4, pixels.data()))));
        texture->setCanCache(false); // muda a cada 150 ms: nao vale encher o atlas
        it = s_glowCache.emplace(key, texture).first;
    }

    const Point topLeft = dest - type->getDisplacement() - (type->getSize().toPoint() - Point(1, 1)) * spriteSize - Point(EthedorAura::MARGIN, EthedorAura::MARGIN);
    g_drawQueue->addTexturedRect(Rect(topLeft, size), it->second, Rect(0, 0, size));
    if (s_glowFloorOn)
        s_glowFloor.emplace_back(Rect(topLeft, size), it->second);
}

void Outfit::resetClothes()
{
    setHead(0);
    setBody(0);
    setLegs(0);
    setFeet(0);
    setMount(0);
    setWings(0);
    setAura(0);
    resetShader();
}

// drawing

bool DrawQueueItemOutfit::cache()
{
    m_texture->update();
    uint64_t hash = (((uint64_t)m_texture->getUniqueId()) << 48) +
        (((uint64_t)m_src.x()) << 36) +
        (((uint64_t)m_src.y()) << 24) +
        (((uint64_t)m_src.width()) << 12) +
        (((uint64_t)m_src.height())) +
        (((uint64_t)m_colors) * 1125899906842597ULL);
    bool drawNow = false;
    Point atlasPos = g_atlas.cache(hash, m_src.size(), drawNow);
    if (atlasPos.x < 0) { return false; } // can't be cached
    if (drawNow) { g_drawCache.bind(); draw(atlasPos); }

    if (!g_drawCache.hasSpace(6))
        return false;

    g_drawCache.addTexturedRect(m_dest, Rect(atlasPos, m_src.size()), m_color);
    return true;
}

void DrawQueueItemOutfit::draw()
{
    if (!m_texture) return;
    Matrix4 mat4;
    for (int x = 0; x < 4; ++x) {
        Color color = Color::getOutfitColor((m_colors >> (x * 8)) & 0xFF);
        mat4(x + 1, 1) = color.rF();
        mat4(x + 1, 2) = color.gF();
        mat4(x + 1, 3) = color.bF();
        mat4(x + 1, 4) = color.aF();
    }
    g_painter->setDrawOutfitLayersProgram();
    g_painter->setMatrixColor(mat4);
    g_painter->setOffset(m_offset);
    g_painter->drawTexturedRect(m_dest, m_texture, m_src);
    g_painter->resetShaderProgram();
}

void DrawQueueItemOutfit::draw(const Point& pos)
{
    if (!m_texture) return;
    Matrix4 mat4;
    for (int x = 0; x < 4; ++x) {
        Color color = Color::getOutfitColor((m_colors >> (x * 8)) & 0xFF);
        mat4(x + 1, 1) = color.rF();
        mat4(x + 1, 2) = color.gF();
        mat4(x + 1, 3) = color.bF();
        mat4(x + 1, 4) = color.aF();
    }
    g_painter->setDrawOutfitLayersProgram();
    g_painter->setMatrixColor(mat4);
    g_painter->setOffset(m_offset);
    g_painter->drawTexturedRect(Rect(pos, m_src.size()), m_texture, m_src);
    g_painter->resetShaderProgram();
}

void DrawQueueItemOutfitWithShader::draw()
{
    if (!m_texture) return;
    PainterShaderProgramPtr shader = g_shaders.getShader(m_shader);
    if (!shader) return DrawQueueItemTexturedRect::draw();
    bool useFramebuffer = m_dest.size() != m_src.size();

    if (useFramebuffer) {
        g_framebuffers.getTemporaryFrameBuffer()->resize(m_src.size());
        g_framebuffers.getTemporaryFrameBuffer()->bind();
        g_painter->clear(Color::alpha);
    }

    Matrix4 mat4;
    for (int x = 0; x < 4; ++x) {
        Color color = Color::getOutfitColor((m_colors >> (x * 8)) & 0xFF);
        mat4(x + 1, 1) = color.rF();
        mat4(x + 1, 2) = color.gF();
        mat4(x + 1, 3) = color.bF();
        mat4(x + 1, 4) = color.aF();
    }
    g_painter->setShaderProgram(shader);
    g_painter->setOffset(m_offset);
    shader->setMatrixColor(mat4);
    shader->setCenter(m_center);
    shader->bindMultiTextures();
    if (useFramebuffer) {
        g_painter->drawTexturedRect(Rect(0, 0, m_src.size()), m_texture, m_src);
    } else {
        g_painter->drawTexturedRect(m_dest, m_texture, m_src);
    }
    g_painter->resetShaderProgram();

    if (useFramebuffer) {
        g_framebuffers.getTemporaryFrameBuffer()->release();
        g_painter->resetColor();
        g_framebuffers.getTemporaryFrameBuffer()->draw(m_dest);
    }
}