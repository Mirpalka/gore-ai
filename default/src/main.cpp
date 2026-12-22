#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <vector>
#include <cmath>
#include <cstdlib>

using namespace geode::prelude;

struct PhysicsPiece {
    CCSprite* sprite = nullptr;
    float vx = 0.f;
    float vy = 0.f;
    float vrot = 0.f;
    bool isBlood = false;
    bool stuck = false;
};

static std::vector<PhysicsPiece> g_pieces;
static bool g_deadMode = false;
static float g_deadTimer = 0.f;
static float g_deadVx = 0.f;
static float g_deadVy = 0.f;
static float g_deadVrot = 0.f;
static bool g_shipSliced = false;

static void spawnTextureSlice(CCSprite* source, CCPoint worldPos, float scale, ccColor3B color, bool rightHalf) {
    if (!source || !source->getTexture()) return;
    auto rect = source->getTextureRect();
    if (rect.size.width <= 4.f || rect.size.height <= 4.f) return;

    float splitRatio = 0.62f;
    CCRect keepRect = rect;
    CCRect dropRect = rect;

    if (rightHalf) {
        keepRect.size.width = rect.size.width * splitRatio;
        dropRect.origin.x = rect.origin.x + keepRect.size.width;
        dropRect.size.width = rect.size.width * (1.f - splitRatio);
    } else {
        keepRect.size.height = rect.size.height * splitRatio;
        dropRect.origin.y = rect.origin.y + keepRect.size.height;
        dropRect.size.height = rect.size.height * (1.f - splitRatio);
    }

    source->setTextureRect(keepRect, source->isTextureRectRotated(), keepRect.size);

    auto piece = CCSprite::createWithTexture(source->getTexture(), dropRect, source->isTextureRectRotated());
    if (!piece) return;

    piece->setColor(color);
    piece->setScale(scale);
    piece->setPosition(worldPos);
    if (source->getParent() && source->getParent()->getParent()) {
        source->getParent()->getParent()->addChild(piece, 150);
    }

    PhysicsPiece p;
    p.sprite = piece;
    p.vx = -60.f + (std::rand() % 180);
    p.vy = 180.f + (std::rand() % 160);
    p.vrot = (std::rand() % 2 == 0 ? 1.f : -1.f) * (320.f + (std::rand() % 300));
    p.isBlood = false;
    g_pieces.push_back(p);
}

static void spawnBloodBath(CCNode* layer, CCPoint pos, int count) {
    if (!layer) return;
    for (int i = 0; i < count; ++i) {
        auto drop = CCSprite::createWithSpriteFrameName("d_circle_01_001.png");
        if (!drop) continue;

        float sz = 0.08f + (std::rand() % 14) * 0.012f;
        drop->setScale(sz);
        drop->setColor({
            static_cast<GLubyte>(175 + (std::rand() % 80)),
            static_cast<GLubyte>(5 + (std::rand() % 20)),
            static_cast<GLubyte>(10 + (std::rand() % 25))
        });
        drop->setPosition(pos);
        layer->addChild(drop, 155);

        float angle = (std::rand() % 360) * 3.14159f / 180.f;
        float speed = 120.f + (std::rand() % 380);

        PhysicsPiece p;
        p.sprite = drop;
        p.vx = std::cos(angle) * speed;
        p.vy = std::sin(angle) * speed + 160.f;
        p.vrot = 0.f;
        p.isBlood = true;
        g_pieces.push_back(p);
    }
}

class $modify(RealisticPlayLayer, PlayLayer) {
    void resetLevel() {
        for (auto& p : g_pieces) {
            if (p.sprite) p.sprite->removeFromParent();
        }
        g_pieces.clear();
        g_deadMode = false;
        g_deadTimer = 0.f;
        g_shipSliced = false;

        if (m_player1) {
            m_player1->setVisible(true);
            m_player1->setRotation(0.f);
        }
        PlayLayer::resetLevel();
    }

    void destroyPlayer(PlayerObject* player, GameObject* obj) {
        if (player != m_player1 || g_deadMode) {
            PlayLayer::destroyPlayer(player, obj);
            return;
        }

        g_deadMode = true;
        g_deadTimer = 1.45f;
        g_deadVx = -140.f - (std::rand() % 110);
        g_deadVy = 310.f + (std::rand() % 120);
        g_deadVrot = 540.f + (std::rand() % 360);

        if (m_objectLayer) {
            spawnBloodBath(m_objectLayer, player->getPosition(), 42);
        }

        if (player->m_isShip && player->m_vehicleSprite) {
            spawnTextureSlice(
                player->m_vehicleSprite,
                player->getPosition(),
                player->getScale(),
                player->getColor(),
                true
            );
        } else if (player->m_iconSprite) {
            spawnTextureSlice(
                player->m_iconSprite,
                player->getPosition(),
                player->getScale(),
                player->getColor(),
                false
            );
        }
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        if (!m_player1 || !m_objectLayer) return;
        float groundY = 105.f;

        // Проверка чирканья о шипы/пилы (внешний контур больше хитбокса)
        if (!g_deadMode && !g_shipSliced && m_objects) {
            CCPoint pPos = m_player1->getPosition();
            for (auto* obj : CCArrayExt<GameObject*>(m_objects)) {
                if (!obj) continue;
                if (obj->m_objectType == GameObjectType::Hazard) {
                    float dist = pPos.getDistance(obj->getPosition());
                    if (dist < 38.f && dist > 16.f) {
                        g_shipSliced = true;
                        CCSprite* target = m_player1->m_isShip ? m_player1->m_vehicleSprite : m_player1->m_iconSprite;
                        spawnTextureSlice(
                            target,
                            pPos,
                            m_player1->getScale(),
                            m_player1->getColor(),
                            true
                        );
                        spawnBloodBath(m_objectLayer, pPos, 12);
                        break;
                    }
                }
            }
        }

        // Физика разлетающихся обломков и брызг BLOOD IN THE BATH
        for (auto& p : g_pieces) {
            if (!p.sprite || p.stuck) continue;
            p.vy -= 980.f * dt;
            CCPoint pos = p.sprite->getPosition();
            pos.x += p.vx * dt;
            pos.y += p.vy * dt;
            p.sprite->setRotation(p.sprite->getRotation() + p.vrot * dt);

            if (pos.y <= groundY) {
                pos.y = groundY;
                if (p.isBlood) {
                    p.stuck = true;
                    p.sprite->setScaleY(p.sprite->getScaleY() * 0.45f);
                    p.sprite->setScaleX(p.sprite->getScaleX() * 1.4f);
                } else {
                    p.vy = -p.vy * 0.48f;
                    p.vx *= 0.72f;
                    p.vrot *= 0.65f;
                    if (std::abs(p.vy) < 35.f) p.stuck = true;
                }
            }
            p.sprite->setPosition(pos);
        }

        // Реалистичное кувыркание мёртвого персонажа
        if (g_deadMode) {
            g_deadTimer -= dt;
            g_deadVy -= 1150.f * dt;
            CCPoint pos = m_player1->getPosition();
            pos.x += g_deadVx * dt;
            pos.y += g_deadVy * dt;
            m_player1->setRotation(m_player1->getRotation() + g_deadVrot * dt);

            if (pos.y <= groundY + 12.f) {
                pos.y = groundY + 12.f;
                g_deadVy = -g_deadVy * 0.55f;
                g_deadVx *= 0.75f;
                g_deadVrot *= 0.6f;
            }
            m_player1->setPosition(pos);

            if (g_deadTimer <= 0.f) {
                g_deadMode = false;
                PlayLayer::destroyPlayer(m_player1, nullptr);
            }
        }
    }
};
