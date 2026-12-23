#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/EndLevelLayer.hpp>

#include <algorithm>
#include <string>

using namespace geode::prelude;

namespace {
	// Estado de la run actual
	int g_totalFrames = 0;
	int g_deathFrames = 0;
	bool g_wasDeadThisFrame = false;
	bool g_usedNoclip = false;
	float g_lastAccuracy = 100.0f;

	constexpr int TAG_PULSE_LOOP = 9092;
	constexpr float END_LABEL_BASE_SCALE = 0.62f;

	// Escala suave e infinita (sin brillo ni cambios de opacidad)
	void playInfinitePulse(CCNode* node, float baseScale, float peakMultiplier) {
		if (!node) return;

		node->stopActionByTag(TAG_PULSE_LOOP);
		node->setScale(baseScale);

		auto grow = CCEaseInOut::create(CCScaleTo::create(0.45f, baseScale * peakMultiplier), 2.f);
		auto shrink = CCEaseInOut::create(CCScaleTo::create(0.45f, baseScale), 2.f);
		auto loopSeq = CCSequence::create(grow, shrink, nullptr);
		auto forever = CCRepeatForever::create(loopSeq);
		forever->setTag(TAG_PULSE_LOOP);

		node->runAction(forever);
	}
}

class $modify(NoclipAccPlayLayer, PlayLayer) {
	void resetLevel() {
		PlayLayer::resetLevel();
		g_totalFrames = 0;
		g_deathFrames = 0;
		g_wasDeadThisFrame = false;
		g_usedNoclip = false;
	}

	void postUpdate(float dt) {
		PlayLayer::postUpdate(dt);

		if (!m_player1 || m_levelEnd || m_isPaused) return;

		g_totalFrames++;
		if (g_wasDeadThisFrame) {
			g_deathFrames++;
			g_wasDeadThisFrame = false;
		}
	}

	void destroyPlayer(PlayerObject* player, GameObject* obj) {
		if (obj && obj == m_anticheatSpike) {
			PlayLayer::destroyPlayer(player, obj);
			return;
		}

		bool estabaMuerto = m_player1 ? m_player1->m_isDead : false;
		PlayLayer::destroyPlayer(player, obj);
		bool ahoraEstaMuerto = m_player1 ? m_player1->m_isDead : false;

		if (!estabaMuerto && !ahoraEstaMuerto) {
			g_usedNoclip = true;
			g_wasDeadThisFrame = true;
		}
	}

	void levelComplete() {
		if (g_totalFrames > 0) {
			float acc = (static_cast<float>(g_totalFrames - g_deathFrames) / static_cast<float>(g_totalFrames)) * 100.0f;
			g_lastAccuracy = std::clamp(acc, 0.0f, 100.0f);
		} else {
			g_lastAccuracy = 100.0f;
		}

		PlayLayer::levelComplete();
	}
};

class $modify(NoclipAccEndLevelLayer, EndLevelLayer) {
	void customSetup() {
		EndLevelLayer::customSetup();

		if (!Mod::get()->getSettingValue<bool>("habilitar-mod")) {
			return;
		}

		bool mostrarEn100 = Mod::get()->getSettingValue<bool>("mostrar-en-100");
		bool debeMostrar = g_usedNoclip || (mostrarEn100 && g_lastAccuracy >= 99.99f);
		if (!debeMostrar) {
			return;
		}

		if (this->getChildByIDRecursive("noclip-acc-endscreen")) {
			return;
		}

		std::string texto = fmt::format("Noclip {:.2f} %", g_lastAccuracy);

		auto label = CCLabelBMFont::create(texto.c_str(), "bigFont.fnt");
		label->setID("noclip-acc-endscreen");
		label->setColor({ 255, 215, 0 });
		label->setScale(END_LABEL_BASE_SCALE);

		CCNode* parent = m_mainLayer ? static_cast<CCNode*>(m_mainLayer) : static_cast<CCNode*>(this);
		auto winSize = CCDirector::get()->getWinSize();

		float posX = winSize.width / 2.f;
		float posY = winSize.height / 2.f - 48.f;

		if (auto statsNode = this->getChildByIDRecursive("attempts-jumps-time-text")) {
			posX = statsNode->getPositionX();
			posY = statsNode->getPositionY() - 56.f;
		}

		label->setPosition({ posX, posY });
		parent->addChild(label, 20);

		if (Mod::get()->getSettingValue<bool>("animacion-pulso")) {
			auto delay = CCDelayTime::create(0.18f);
			auto startLoop = CCCallFuncO::create(
				this,
				callfuncO_selector(NoclipAccEndLevelLayer::triggerInfinitePulse),
				label
			);
			label->runAction(CCSequence::create(delay, startLoop, nullptr));
		}
	}

	void triggerInfinitePulse(CCObject* target) {
		if (auto label = typeinfo_cast<CCLabelBMFont*>(target)) {
			float mult = static_cast<float>(Mod::get()->getSettingValue<double>("intensidad-pulso"));
			playInfinitePulse(label, END_LABEL_BASE_SCALE, mult);
		}
	}
};
