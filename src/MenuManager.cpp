#include "MenuManager.h"
#include "rms/RecordStoreException.h"
#include "rms/RecordStoreNotOpenException.h"
#include "rms/RecordStore.h"
#include "lcdui/FontStorage.h"
#include "TextRender.h"
#include "RecordManager.h"
#include "Micro.h"
#include "LevelLoader.h"
#include "GameMenu.h"
#include "SettingsStringRender.h"
#include "utils/Time.h"

MenuManager::MenuManager(Micro* micro)
{
    this->micro = micro;
    helpSeparatorText = std::make_unique<TextRender>("", micro); // Empty separator for help menus
}

MenuManager::~MenuManager()
{
    // recordManager is automatically deleted by unique_ptr
    // All TextRender vectors are automatically cleaned up by unique_ptr
}

void MenuManager::initializePhase(int phase)
{
    int levelIndex;
    switch (phase) {
    case 1:
        // Initialize basic state and open record store
        playerName = defaultPlayerName; // std::array copy
        onOffOptions = { "On", "Off" };
        inputMethodNames = { "Keyset 1", "Keyset 2", "Keyset 3" };
        recordManager = std::make_unique<RecordManager>();
        finishTime = -1L;
        finishTimeSeconds = -1;
        finishTimeCentiseconds = -1;
        finishTimeFormatted.clear();
        isRecordStoreOpened = false;
        savedStateBuffer = std::vector<int8_t>(19);

        // Initialize buffer to -127 (uninitialized marker)
        for (int i = 0; i < 19; ++i) {
            savedStateBuffer[i] = -127;
        }

        try {
            recordStore = RecordStore::openRecordStore("GDTRStates", true);
            isRecordStoreOpened = true;
            return;
        } catch (RecordStoreException& e) {
            isRecordStoreOpened = false;
            return;
        }
    case 2: {
        // Load saved state from record store
        savedStateRecordId = -1;

        RecordEnumeration* records;
        try {
            records = recordStore->enumerateRecords(nullptr, nullptr, false);
        } catch (RecordStoreNotOpenException& e) {
            return;
        }

        std::vector<int8_t> recordData;
        if (records->numRecords() > 0) {
            try {
                recordData = records->nextRecord();
                records->reset();
                savedStateRecordId = records->nextRecordId();
            } catch (RecordStoreException& e) {
                return;
            }

            if (recordData.size() <= 19) {
                for (std::size_t i = 0; i < recordData.size(); ++i) {
                    savedStateBuffer[i] = recordData[i];
                }
            }

            records->destroy();
        }

        // Load player name from buffer (indices 16-18)
        recordData = loadPlayerName(16, (int8_t)-1);
        if (!recordData.empty() && recordData[0] != -1) {
            for (levelIndex = 0; levelIndex < 3; ++levelIndex) {
                playerName[levelIndex] = static_cast<char>(recordData[levelIndex]);
            }
        }

        // Cheat code detection: "RKE" unlocks all
        if (playerName[0] == 82 && playerName[1] == 75 && playerName[2] == 69) {
            maxAvailableLeagues = 3; // All 4 leagues
            maxAvailableLevels = 2; // Cheat mode (unlocks all levels)
            maxUnlockedTracksPerLevel[0] = (int8_t)(micro->levelLoader->trackNames[0].size() - 1);
            maxUnlockedTracksPerLevel[1] = (int8_t)(micro->levelLoader->trackNames[1].size() - 1);
            maxUnlockedTracksPerLevel[2] = (int8_t)(micro->levelLoader->trackNames[2].size() - 1);
            return;
        }

        // Default progression state
        maxAvailableLeagues = 0;
        maxAvailableLevels = 1;
        maxUnlockedTracksPerLevel[0] = 0;
        maxUnlockedTracksPerLevel[1] = 0;
        maxUnlockedTracksPerLevel[2] = -1;
    }
        return;
    case 3:
        // Apply settings from saved state
        perspectiveDisabled = loadSavedStateValue(0, perspectiveDisabled);
        shadowsDisabled = loadSavedStateValue(1, shadowsDisabled);
        driverSpriteDisabled = loadSavedStateValue(2, driverSpriteDisabled);
        bikeSpriteDisabled = loadSavedStateValue(3, bikeSpriteDisabled);
        inputMethod = loadSavedStateValue(14, inputMethod);
        lookAheadDisabled = loadSavedStateValue(4, lookAheadDisabled);
        lastSelectedTrack = loadSavedStateValue(11, lastSelectedTrack);
        lastSelectedLevel = loadSavedStateValue(10, lastSelectedLevel);
        lastSelectedLeague = loadSavedStateValue(12, lastSelectedLeague);
        unknownSetting15 = loadSavedStateValue(15, unknownSetting15);
        savedLevelBeforeMenu = lastSelectedLevel;
        savedTrackBeforeMenu = lastSelectedTrack;

        // Skip progression loading for cheat code
        if (playerName[0] != 82 || playerName[1] != 75 || playerName[2] != 69) {
            maxAvailableLeagues = loadSavedStateValue(5, maxAvailableLeagues);
            maxAvailableLevels = loadSavedStateValue(6, maxAvailableLevels);

            for (levelIndex = 0; levelIndex < 3; ++levelIndex) {
                maxUnlockedTracksPerLevel[levelIndex] = loadSavedStateValue(7 + levelIndex, maxUnlockedTracksPerLevel[levelIndex]);
            }
        }

        try {
            lastSelectedTrackPerLevel.at(lastSelectedLevel) = lastSelectedTrack;
        } catch (std::exception& e) {
            lastSelectedLevel = 0;
            lastSelectedTrack = 0;
            lastSelectedTrackPerLevel[lastSelectedLevel] = lastSelectedTrack;
        }

        // Apply graphics and physics settings
        LevelLoader::isEnabledPerspective = perspectiveDisabled == 0;
        LevelLoader::isEnabledShadows = shadowsDisabled == 0;
        micro->gamePhysics->setEnableLookAhead(lookAheadDisabled == 0);
        micro->gameCanvas->setInputConfigIndex(inputMethod);
        micro->gameCanvas->setInputConfigEnabled(unknownGraphicsSetting == 0); // unknownGraphicsSetting never read
        allLeagueNames = { "100cc", "175cc", "220cc", "325cc" };
        trackNamesByLevel = micro->levelLoader->trackNames;
        if (maxAvailableLeagues < 3) {
            this->leagueNames = { "100cc", "175cc", "220cc" };
        } else {
            this->leagueNames = allLeagueNames;
        }

        highscoreLeagueViewIndex = lastSelectedLeague;
        return;
    case 4: {
        // Create main menu screens
        mainMenu = std::make_unique<GameMenu>("Main", micro, nullptr);
        playMenu = std::make_unique<GameMenu>("Play", micro, mainMenu.get());
        optionsMenu = std::make_unique<GameMenu>("Options", micro, mainMenu.get());
        aboutMenu = std::make_unique<GameMenu>("About", micro, mainMenu.get());
        helpMenu = std::make_unique<GameMenu>("Help", micro, mainMenu.get());
        backSetting = std::make_unique<SettingsStringRender>("Back", 0, this, std::vector<std::string>(), false, micro, mainMenu.get(), true);
        goToMainSetting = std::make_unique<SettingsStringRender>("Go to Main", 0, this, std::vector<std::string>(), false, micro, mainMenu.get(), true);
        continueSetting = std::make_unique<SettingsStringRender>("Continue", 0, this, std::vector<std::string>(), false, micro, mainMenu.get(), true);
        playMenuSetting = std::make_unique<SettingsStringRender>("Play Menu", 0, this, std::vector<std::string>(), false, micro, mainMenu.get(), true);

        std::shared_ptr boldSmallFont = FontStorage::getFont(Font::STYLE_BOLD, Font::SIZE_SMALL);
        if (aboutMenu->xPos + boldSmallFont->stringWidth("http://www.codebrew.se/") >= getCanvasWidth()) {
            codebrewLinkText = std::make_unique<TextRender>("www.codebrew.se", micro);
        } else {
            codebrewLinkText = std::make_unique<TextRender>("http://www.codebrew.se/", micro);
        }

        codebrewLinkText->setFont(boldSmallFont);
        highscoreMenu = std::make_unique<GameMenu>("Highscore", micro, playMenu.get());
        finishedTrackMenu = std::make_unique<GameMenu>("Finished!", micro, playMenu.get());
    }
        return;
    case 5:
        // Create ingame and confirmation menus
        ingameMenu = std::make_unique<GameMenu>("Ingame", micro, playMenu.get());
        enterNameMenu = std::make_unique<GameMenu>("Enter Name", micro, finishedTrackMenu.get(), playerName.data());
        confirmClearHighscoresMenu = std::make_unique<GameMenu>("Confirm Clear", micro, optionsMenu.get());
        confirmFullResetMenu = std::make_unique<GameMenu>("Confirm Reset", micro, confirmClearHighscoresMenu.get());
        playMenuTask = std::make_unique<PhysicsElemOrMenuItem>("Play Menu", playMenu.get(), this);
        optionsTask = std::make_unique<PhysicsElemOrMenuItem>("Options", optionsMenu.get(), this);
        helpTask = std::make_unique<PhysicsElemOrMenuItem>("Help", helpMenu.get(), this);
        aboutTask = std::make_unique<PhysicsElemOrMenuItem>("About", aboutMenu.get(), this);
        exitGameSetting = std::make_unique<SettingsStringRender>("Exit Game", 0, this, std::vector<std::string>(), false, micro, mainMenu.get(), true);
        mainMenu->addMenuElement(playMenuTask.get());
        mainMenu->addMenuElement(optionsTask.get());
        mainMenu->addMenuElement(helpTask.get());
        mainMenu->addMenuElement(aboutTask.get());
        mainMenu->addMenuElement(exitGameSetting.get());
        levelSetting = std::make_unique<SettingsStringRender>("Level", lastSelectedLevel, this, levelNames, false, micro, playMenu.get(), false);
        trackSetting = std::make_unique<SettingsStringRender>("Track", lastSelectedTrackPerLevel[lastSelectedLevel], this, trackNamesByLevel[lastSelectedLevel], false, micro, playMenu.get(), false);
        leagueSetting = std::make_unique<SettingsStringRender>("League", lastSelectedLeague, this, leagueNames, false, micro, playMenu.get(), false);

        try {
            trackSetting->setAvailableOptions(maxUnlockedTracksPerLevel[lastSelectedLevel]);
        } catch (std::exception& e) {
            trackSetting->setAvailableOptions(0);
        }

        levelSetting->setAvailableOptions(maxAvailableLevels);
        leagueSetting->setAvailableOptions(maxAvailableLeagues);
        highscoreTask = std::make_unique<PhysicsElemOrMenuItem>("Highscore", highscoreMenu.get(), this);
        highscoreMenu->addMenuElement(backSetting.get());
        startTask = std::make_unique<SettingsStringRender>("Start>", 0, this, std::vector<std::string>(), false, micro, mainMenu.get(), true);
        playMenu->addMenuElement(startTask.get());
        playMenu->addMenuElement(levelSetting.get());
        playMenu->addMenuElement(trackSetting.get());
        playMenu->addMenuElement(leagueSetting.get());
        playMenu->addMenuElement(highscoreTask.get());
        playMenu->addMenuElement(goToMainSetting.get());

        perspectiveSetting = std::make_unique<SettingsStringRender>("Perspective", perspectiveDisabled, this, onOffOptions, true, micro, optionsMenu.get(), false);
        shadowsSetting = std::make_unique<SettingsStringRender>("Shadows", shadowsDisabled, this, onOffOptions, true, micro, optionsMenu.get(), false);
        driverSpriteSetting = std::make_unique<SettingsStringRender>("Driver sprite", driverSpriteDisabled, this, onOffOptions, true, micro, optionsMenu.get(), false);
        bikeSpriteSetting = std::make_unique<SettingsStringRender>("Bike sprite", bikeSpriteDisabled, this, onOffOptions, true, micro, optionsMenu.get(), false);
        inputSetting = std::make_unique<SettingsStringRender>("Input", inputMethod, this, inputMethodNames, false, micro, optionsMenu.get(), false);
        lookAheadSetting = std::make_unique<SettingsStringRender>("Look ahead", lookAheadDisabled, this, onOffOptions, true, micro, optionsMenu.get(), false);
        clearHighscoreTask = std::make_unique<PhysicsElemOrMenuItem>("Clear highscore", confirmClearHighscoresMenu.get(), this);
        return;
    case 6:
        // Populate options menu and create help menus
        optionsMenu->addMenuElement(perspectiveSetting.get());
        optionsMenu->addMenuElement(shadowsSetting.get());
        optionsMenu->addMenuElement(driverSpriteSetting.get());
        optionsMenu->addMenuElement(bikeSpriteSetting.get());
        optionsMenu->addMenuElement(inputSetting.get());
        optionsMenu->addMenuElement(lookAheadSetting.get());
        optionsMenu->addMenuElement(clearHighscoreTask.get());
        optionsMenu->addMenuElement(backSetting.get());
        confirmNoSetting = std::make_unique<SettingsStringRender>("No", 0, this, std::vector<std::string>(), false, micro, mainMenu.get(), true);
        confirmYesSetting = std::make_unique<SettingsStringRender>("Yes", 0, this, std::vector<std::string>(), false, micro, mainMenu.get(), true);
        fullResetTask = std::make_unique<PhysicsElemOrMenuItem>("Full Reset", confirmFullResetMenu.get(), this);
        addMultilineTextToMenu(confirmClearHighscoresMenu.get(), "Clearing the highscores can not be undone. It will remove all the registered times on all tracks.");
        addMultilineTextToMenu(confirmClearHighscoresMenu.get(), "Would you like to clear the highscores?");
        confirmClearHighscoresMenu->addMenuElement(confirmNoSetting.get());
        confirmClearHighscoresMenu->addMenuElement(confirmYesSetting.get());
        confirmClearHighscoresMenu->addMenuElement(fullResetTask.get());
        addMultilineTextToMenu(confirmFullResetMenu.get(), "A full reset can not be undone. It will relock all tracks and leagues and clear back all settings to default. A full reset will exit the application.");
        addMultilineTextToMenu(confirmFullResetMenu.get(), "Would you like to do a full reset?");
        confirmFullResetMenu->addMenuElement(confirmNoSetting.get());
        confirmFullResetMenu->addMenuElement(confirmYesSetting.get());
        helpObjectiveMenu = std::make_unique<GameMenu>("Objective", micro, helpMenu.get());
        helpObjectiveTask = std::make_unique<PhysicsElemOrMenuItem>("Objective", helpObjectiveMenu.get(), this);
        addMultilineTextToMenu(helpObjectiveMenu.get(), "Race to the finish line as fast as you can without crashing. By leaning forward and backward you can adjust the rotation of your bike. By landing on both wheels after jumping, your bike won't crash as easily. Beware, the levels tend to get harder and harder...");
        helpObjectiveMenu->addMenuElement(backSetting.get());
        helpMenu->addMenuElement(helpObjectiveTask.get());
        helpKeysMenu = std::make_unique<GameMenu>("Keys", micro, helpMenu.get());
        helpKeysTask = std::make_unique<PhysicsElemOrMenuItem>("Keys", helpKeysMenu.get(), this);
        addMultilineTextToMenu(helpKeysMenu.get(), "- " + inputMethodNames[0] + " -");
        addMultilineTextToMenu(helpKeysMenu.get(), "UP accelerates, DOWN brakes, RIGHT leans forward and LEFT leans backward. 1 accelerates and leans backward. 3 accelerates and leans forward. 7 brakes and leans backward. 9 brakes and leans forward.");
        helpKeysMenu->addMenuElement(helpSeparatorText.get());
        addMultilineTextToMenu(helpKeysMenu.get(), "- " + inputMethodNames[1] + " -");
        addMultilineTextToMenu(helpKeysMenu.get(), "1 accelerates, 4 brakes, 6 leans forward and 5 leans backward.");
        helpKeysMenu->addMenuElement(helpSeparatorText.get());
        addMultilineTextToMenu(helpKeysMenu.get(), "- " + inputMethodNames[2] + " -");
        addMultilineTextToMenu(helpKeysMenu.get(), "3 accelerates, 6 brakes, 5 leans forward and 4 leans backward.");
        helpKeysMenu->addMenuElement(backSetting.get());
        helpMenu->addMenuElement(helpKeysTask.get());
        helpUnlockingMenu = std::make_unique<GameMenu>("Unlocking", micro, helpMenu.get());
        helpUnlockingTask = std::make_unique<PhysicsElemOrMenuItem>("Unlocking", helpUnlockingMenu.get(), this);
        addMultilineTextToMenu(helpUnlockingMenu.get(), "By completing the easier levels, new levels will be unlocked. You will also gain access to higher leagues where more advanced bikes with different characteristics are available.");
        helpUnlockingMenu->addMenuElement(backSetting.get());
        helpMenu->addMenuElement(helpUnlockingTask.get());
        helpHighscoreDescriptionMenu = std::make_unique<GameMenu>("Highscore", micro, helpMenu.get());
        helpHighscoreTask = std::make_unique<PhysicsElemOrMenuItem>("Highscore", helpHighscoreDescriptionMenu.get(), this);
        addMultilineTextToMenu(helpHighscoreDescriptionMenu.get(), "The three best times on every track are saved for each league. When beating a time on a track you will be asked to enter your name. The highscores can be viewed from the Play Menu. By pressing left and right in the highscore view you can view the highscore for a specific league. The highscore can be cleared from the options menu.");
        helpHighscoreDescriptionMenu->addMenuElement(backSetting.get());
        helpMenu->addMenuElement(helpHighscoreTask.get());
        return;
    case 7:
        // Create help options description menu
        helpOptionsDescriptionMenu = std::make_unique<GameMenu>("Options", micro, helpMenu.get());
        helpOptionsTask = std::make_unique<PhysicsElemOrMenuItem>("Options", helpOptionsDescriptionMenu.get(), this);

        addMultilineTextToMenu(helpOptionsDescriptionMenu.get(), "Perspective: On/Off");
        addMultilineTextToMenu(helpOptionsDescriptionMenu.get(), "Default: <On>. Turns on and off the perspective view of the tracks.");
        helpOptionsDescriptionMenu->addMenuElement(helpSeparatorText.get());
        addMultilineTextToMenu(helpOptionsDescriptionMenu.get(), "Shadows: On/Off");
        addMultilineTextToMenu(helpOptionsDescriptionMenu.get(), "Default: <On>. Turns on and off the shadows.");
        helpOptionsDescriptionMenu->addMenuElement(helpSeparatorText.get());
        addMultilineTextToMenu(helpOptionsDescriptionMenu.get(), "Driver Sprite: On / Off");
        addMultilineTextToMenu(helpOptionsDescriptionMenu.get(), "Default: <On>. <On> uses a texture for the driver. <Off> uses line graphics.");
        helpOptionsDescriptionMenu->addMenuElement(helpSeparatorText.get());
        addMultilineTextToMenu(helpOptionsDescriptionMenu.get(), "Bike Sprite: On / Off");
        addMultilineTextToMenu(helpOptionsDescriptionMenu.get(), "Default: <On>. <On> uses a texture for the bike. <Off> uses line graphics.");
        helpOptionsDescriptionMenu->addMenuElement(helpSeparatorText.get());
        addMultilineTextToMenu(helpOptionsDescriptionMenu.get(), "Input: Keyset 1,2,3 ");
        addMultilineTextToMenu(helpOptionsDescriptionMenu.get(), "Default: <1>. Determines which type of input should be used when playing. See \"Keys\" in the help menu for more info.");
        helpOptionsDescriptionMenu->addMenuElement(helpSeparatorText.get());
        addMultilineTextToMenu(helpOptionsDescriptionMenu.get(), "Look ahead: On/Off");
        addMultilineTextToMenu(helpOptionsDescriptionMenu.get(), "Default: <On>. Turns on and off smart camera movement.");
        helpOptionsDescriptionMenu->addMenuElement(helpSeparatorText.get());
        addMultilineTextToMenu(helpOptionsDescriptionMenu.get(), "Clear highscore");
        addMultilineTextToMenu(helpOptionsDescriptionMenu.get(), "Lets you clear the highscores. Here you can also do a \"Full Reset\" which will reset the game to original state (clear settings, highscores, unlocked levels and leagues).");
        helpOptionsDescriptionMenu->addMenuElement(helpSeparatorText.get());
        helpOptionsDescriptionMenu->addMenuElement(backSetting.get());
        helpMenu->addMenuElement(helpOptionsTask.get());
        helpMenu->addMenuElement(backSetting.get());
        addMultilineTextToMenu(aboutMenu.get(), "\"Gravity Defied - Trial Racing\" v1.0 by Codebrew Software © 2004.");
        addMultilineTextToMenu(aboutMenu.get(), "brought 2 you by pascha.                For information visit:");
        aboutMenu->addMenuElement(codebrewLinkText.get());
        aboutMenu->addMenuElement(backSetting.get());
        nextTrackSetting = std::make_unique<SettingsStringRender>("Track: " + micro->levelLoader->getName(0, 1), 0, this, std::vector<std::string>(), false, micro, mainMenu.get(), true);
        restartTrackSetting = std::make_unique<SettingsStringRender>("Restart: " + micro->levelLoader->getName(0, 0), 0, this, std::vector<std::string>(), false, micro, mainMenu.get(), true);
        ingameMenu->addMenuElement(continueSetting.get());
        ingameMenu->addMenuElement(restartTrackSetting.get());
        ingameMenu->addMenuElement(optionsTask.get());
        ingameMenu->addMenuElement(helpTask.get());
        ingameMenu->addMenuElement(playMenuSetting.get());
        okSetting = std::make_unique<SettingsStringRender>("Ok", 0, this, std::vector<std::string>(), false, micro, mainMenu.get(), true);
        nameEntrySetting = std::make_unique<SettingsStringRender>("Name - " + std::string(playerName.data()), 0, this, std::vector<std::string>(), false, micro, mainMenu.get(), true);
        okCommand = std::make_unique<Command>("Ok", 4, 1);
        backCommand = std::make_unique<Command>("Back", 2, 1);
        switchToMenu(mainMenu.get(), false);

        menuBackgroundImage = std::make_unique<Image>("raster.png");

    default:
        break;
    }
}

void MenuManager::addMultilineTextToMenu(GameMenu* menu, const std::string& text)
{
    auto textRenders = TextRender::makeMultilineTextRenders(text, micro, micro->gameCanvas->getWidth());

    for (auto& textRender : textRenders) {
        menu->addMenuElement(textRender.get());
        multilineTextRenders.push_back(std::move(textRender));
    }
}

bool MenuManager::consumeShouldStartRaceFlag()
{
    if (shouldStartRaceImmediately) {
        shouldStartRaceImmediately = false;
        return true;
    } else {
        return false;
    }
}

void MenuManager::saveHighscoreAndShowResults()
{
    // Save the record and update progression
    recordManager->addRecord(leagueSetting->getCurrentOptionPos(), playerName.data(), finishTime);
    recordManager->writeRecordInfo();
    isAllTracksCompletedAtLevel = false;
    finishedTrackMenu->clearVector();
    finishedTrackMenuTextRenders.clear();
    finishedTrackMenuTextRenders.push_back(std::make_unique<TextRender>("Time: " + finishTimeFormatted, micro));
    finishedTrackMenu->addMenuElement(finishedTrackMenuTextRenders.back().get());
    std::vector<std::string> recordDescriptions = recordManager->getRecordDescription(leagueSetting->getCurrentOptionPos());

    for (std::size_t i = 0; i < recordDescriptions.size(); ++i) {
        if (recordDescriptions[i] != "") {
            finishedTrackMenuTextRenders.push_back(std::make_unique<TextRender>(std::to_string(i + 1) + "." + recordDescriptions[i], micro));
            finishedTrackMenu->addMenuElement(finishedTrackMenuTextRenders.back().get());
        }
    }

    recordManager->closeRecordStore();
    int8_t newlyUnlockedLeague = -1;
    if (trackSetting->getMaxAvailableOptionPos() >= trackSetting->getCurrentOptionPos()) {
        trackSetting->setAvailableOptions(trackSetting->getCurrentOptionPos() + 1 < maxUnlockedTracksPerLevel[levelSetting->getCurrentOptionPos()] ? maxUnlockedTracksPerLevel[levelSetting->getCurrentOptionPos()] : trackSetting->getCurrentOptionPos() + 1);
        maxUnlockedTracksPerLevel[levelSetting->getCurrentOptionPos()] = (int8_t)trackSetting->getMaxAvailableOptionPos() < maxUnlockedTracksPerLevel[levelSetting->getCurrentOptionPos()] ? maxUnlockedTracksPerLevel[levelSetting->getCurrentOptionPos()] : (int8_t)trackSetting->getMaxAvailableOptionPos();
    }

    // Check if all tracks at this level are completed
    if (trackSetting->getCurrentOptionPos() == trackSetting->getMaxOptionPos()) {
        isAllTracksCompletedAtLevel = true;
        switch (levelSetting->getCurrentOptionPos()) {
        case 0:
            if (newlyUnlockedLeague < 1) {
                newlyUnlockedLeague = 1;
                newlyUnlockedLeague = 1;
                leagueSetting->setAvailableOptions(newlyUnlockedLeague);
            }
            break;
        case 1:
            if (newlyUnlockedLeague < 2) {
                newlyUnlockedLeague = 2;
                newlyUnlockedLeague = 2;
                leagueSetting->setAvailableOptions(newlyUnlockedLeague);
            }
            break;
        case 2:
            if (newlyUnlockedLeague < 3) {
                newlyUnlockedLeague = 3;
                newlyUnlockedLeague = 3;
                leagueSetting->setOptionsList(allLeagueNames);
                leagueNames = allLeagueNames;
                leagueSetting->setAvailableOptions(newlyUnlockedLeague);
            }
        }

        levelSetting->setAvailableOptions(levelSetting->getMaxAvailableOptionPos() + 1);
        if (maxUnlockedTracksPerLevel[levelSetting->getMaxAvailableOptionPos()] == -1) {
            maxUnlockedTracksPerLevel[levelSetting->getMaxAvailableOptionPos()] = 0;
        }
    }

    int completedTrackCount = countRecordStoresForLevel(levelSetting->getCurrentOptionPos());
    addMultilineTextToMenu(finishedTrackMenu.get(), completedTrackCount + " of " + std::to_string(trackNamesByLevel[levelSetting->getCurrentOptionPos()].size()) + " tracks in " + levelNames[levelSetting->getCurrentOptionPos()] + " completed.");
    if (!isAllTracksCompletedAtLevel) {
        restartTrackSetting->setText("Restart: " + micro->levelLoader->getName(levelSetting->getCurrentOptionPos(), trackSetting->getCurrentOptionPos()));
        nextTrackSetting->setText("Next: " + micro->levelLoader->getName(savedLevelBeforeMenu, savedTrackBeforeMenu + 1));
    } else {
        if (levelSetting->getCurrentOptionPos() < levelSetting->getMaxOptionPos()) {
            levelSetting->setCurentOptionPos(levelSetting->getCurrentOptionPos() + 1);
            trackSetting->setCurentOptionPos(0);
            trackSetting->setAvailableOptions(maxUnlockedTracksPerLevel[levelSetting->getCurrentOptionPos()]);
        }

        if (newlyUnlockedLeague != -1) {
            addMultilineTextToMenu(finishedTrackMenu.get(), "Congratultions! You have successfully unlocked a new league: " + leagueNames[newlyUnlockedLeague]);
            if (newlyUnlockedLeague == 3) {
                finishedTrackMenuTextRenders.push_back(std::make_unique<TextRender>("Enjoy...", micro));
                finishedTrackMenu->addMenuElement(finishedTrackMenuTextRenders.back().get());
            }

            showAlert("League unlocked", "You have successfully unlocked a new league: " + leagueNames[newlyUnlockedLeague], nullptr);
        } else {
            bool allTracksCompleted = true;

            for (int levelIndex = 0; levelIndex < 3; ++levelIndex) {
                if (maxUnlockedTracksPerLevel[levelIndex] != static_cast<int>(micro->levelLoader->trackNames[levelIndex].size() - 1)) {
                    allTracksCompleted = false;
                }
            }

            if (!allTracksCompleted) {
                addMultilineTextToMenu(finishedTrackMenu.get(), "You have completed all tracks at this level.");
            }
        }
    }

    if (!isAllTracksCompletedAtLevel) {
        finishedTrackMenu->addMenuElement(nextTrackSetting.get());
    }

    restartTrackSetting->setText("Restart: " + micro->levelLoader->getName(savedLevelBeforeMenu, savedTrackBeforeMenu));
    finishedTrackMenu->addMenuElement(restartTrackSetting.get());
    finishedTrackMenu->addMenuElement(playMenuSetting.get());
    switchToMenu(finishedTrackMenu.get(), false);
}

void MenuManager::requestRepaint()
{
    micro->gameCanvas->repaint();
}

int MenuManager::getCanvasHeight()
{
    return micro->gameCanvas->getHeight();
}

int MenuManager::getCanvasWidth()
{
    return micro->gameCanvas->getWidth();
}

void MenuManager::runMenuLoop(int menuType)
{
    isMenuRenderingBlocked = false;
    switch (menuType) {
    // main menu
    case 0:
        switchToMenu(mainMenu.get(), false);
        micro->gamePhysics->enableGenerateInputAI();
        shouldStartRaceImmediately = true;
        break;
    // in-game menu
    case 1:
        savedLevelBeforeMenu = levelSetting->getCurrentOptionPos();
        savedTrackBeforeMenu = trackSetting->getCurrentOptionPos();
        restartTrackSetting->setText("Restart: " + micro->levelLoader->getName(savedLevelBeforeMenu, savedTrackBeforeMenu));
        shouldStartRaceImmediately = false;
        switchToMenu(ingameMenu.get(), false);
        break;
    // finished track menu
    case 2: {
        menuLoopStartTime = Time::currentTimeMillis();
        finishedTrackMenu->clearVector();
        savedLevelBeforeMenu = levelSetting->getCurrentOptionPos();
        savedTrackBeforeMenu = trackSetting->getCurrentOptionPos();
        recordManager->openRecordStore(levelSetting->getCurrentOptionPos(), trackSetting->getCurrentOptionPos());
        int newRecordPosition = recordManager->getPosOfNewRecord(leagueSetting->getCurrentOptionPos(), finishTime);
        finishTimeFormatted = formatTime(finishTime);
        if (newRecordPosition >= 0 && newRecordPosition <= 2) {
            // New record is in top 3 - show name entry
            finishedTrackMenuTextRenders.clear();
            finishedTrackMenuTextRenders.push_back(std::make_unique<TextRender>("", micro));
            TextRender* firstPlaceText = finishedTrackMenuTextRenders.back().get();
            firstPlaceText->setDx(GameCanvas::spriteSizeX[5] + 1);
            switch (newRecordPosition) {
            case 0:
                firstPlaceText->setText("First place!");
                firstPlaceText->setDrawSprite(true, 5);
                break;
            case 1:
                firstPlaceText->setText("Second place!");
                firstPlaceText->setDrawSprite(true, 6);
                break;
            case 2:
                firstPlaceText->setText("Third place!");
                firstPlaceText->setDrawSprite(true, 7);
            }

            finishedTrackMenu->addMenuElement(firstPlaceText);
            finishedTrackMenuTextRenders.push_back(std::make_unique<TextRender>("" + finishTimeFormatted, micro));
            TextRender* timeText = finishedTrackMenuTextRenders.back().get();
            timeText->setDx(GameCanvas::spriteSizeX[5] + 1);
            finishedTrackMenu->addMenuElement(timeText);
            finishedTrackMenu->addMenuElement(okSetting.get());
            finishedTrackMenu->addMenuElement(nameEntrySetting.get());
            switchToMenu(finishedTrackMenu.get(), false);
            isMenuRenderingBlocked = false;
        } else {
            saveHighscoreAndShowResults();
        }
    } break;
    default:
        switchToMenu(mainMenu.get(), false);
        break;
    }

    int64_t loopStartTime = Time::currentTimeMillis();
    micro->gameCanvas->isDrawingTime = false;
    int64_t lastFrameTime = 0L;
    int8_t targetFrameTimeMs = 50; // 20 FPS target
    micro->gamePhysics->captureRenderSnapshot();
    micro->gameToMenu();

    while (micro->isInGameMenu && micro->isGameLoopRunning && currentGameMenu != nullptr) {
        int64_t currentTime;
        if (micro->gamePhysics->isGenerateInputAI) {
            int physicsResult;
            if ((physicsResult = micro->gamePhysics->updatePhysics()) != 0 && physicsResult != 4) {
                micro->gamePhysics->resetPhysicsState(true);
            }

            micro->gamePhysics->captureRenderSnapshot();
            requestRepaint();
            if ((currentTime = Time::currentTimeMillis()) - lastFrameTime < (int64_t)targetFrameTimeMs) {
                // Frame limiting - sleep to maintain 20 FPS
                Time::sleep((int64_t)targetFrameTimeMs - (currentTime - lastFrameTime) < 1L ? 1L : (int64_t)targetFrameTimeMs - (currentTime - lastFrameTime));

                lastFrameTime = Time::currentTimeMillis();
            } else {
                lastFrameTime = currentTime;
            }
        } else {
            targetFrameTimeMs = 50;
            if ((currentTime = Time::currentTimeMillis()) - lastFrameTime < (int64_t)targetFrameTimeMs) {
                Time::sleep((int64_t)targetFrameTimeMs - (currentTime - lastFrameTime) < 1L ? 1L : (int64_t)targetFrameTimeMs - (currentTime - lastFrameTime));

                lastFrameTime = Time::currentTimeMillis();
            } else {
                lastFrameTime = currentTime;
            }

            if (micro->isInGameMenu) {
                requestRepaint();
            }
        }
    }

    micro->timeMs += Time::currentTimeMillis() - loopStartTime;
    micro->gameCanvas->isDrawingTime = true;
    if (currentGameMenu == nullptr) {
        micro->isGameLoopRunning = false;
    }
}

/* synchronized */ void MenuManager::renderMenuOverGame(Graphics* graphics)
{
    // Render menu on top of game (for pause menu)
    if (currentGameMenu != nullptr && !isMenuRenderingBlocked) {
        micro->gameCanvas->drawGame(graphics);
        tileBackgroundImage(graphics);
        currentGameMenu->render(graphics);
    }
}

void MenuManager::tileBackgroundImage(Graphics* graphics)
{
    // Tile the raster background image across the entire canvas
    for (int y = 0; y < getCanvasHeight(); y += menuBackgroundImage->getHeight()) {
        for (int x = 0; x < getCanvasWidth(); x += menuBackgroundImage->getWidth()) {
            graphics->drawImage(menuBackgroundImage.get(), x, y, 20);
        }
    }
}

void MenuManager::processNonFireKey(int keyCode)
{
    if (micro->gameCanvas->getGameAction(keyCode) != 8) {
        // if not fire
        processKey(keyCode);
    }
}

void MenuManager::processKey(int keyCode)
{
    if (currentGameMenu != nullptr) {
        switch (micro->gameCanvas->getGameAction(keyCode)) {
        case 1: // UP
            currentGameMenu->processGameActionUp();
            return;
        case 2: // LEFT
            currentGameMenu->processGameActionUpd(3);
            if (currentGameMenu == highscoreMenu.get()) {
                --highscoreLeagueViewIndex;
                if (highscoreLeagueViewIndex < 0) {
                    highscoreLeagueViewIndex = 0;
                }

                refreshHighscoreDisplay(highscoreLeagueViewIndex);
            }
        case 3:
        case 4:
        case 7:
        default:
            break;
        case 5: // RIGHT
            currentGameMenu->processGameActionUpd(2);
            if (currentGameMenu == highscoreMenu.get()) {
                ++highscoreLeagueViewIndex;
                if (highscoreLeagueViewIndex > leagueSetting->getMaxAvailableOptionPos()) {
                    highscoreLeagueViewIndex = leagueSetting->getMaxAvailableOptionPos();
                }

                refreshHighscoreDisplay(highscoreLeagueViewIndex);
                return;
            }
            break;
        case 6: // DOWN
            currentGameMenu->processGameActionDown();
            return;
        case 8: // FIRE
            currentGameMenu->processGameActionUpd(1);
            return;
        }
    }
}

void MenuManager::handleCommand(Command* command, Displayable* displayable)
{
    (void)displayable;
    if (command == okCommand.get()) {
        if (currentGameMenu != nullptr) {
            currentGameMenu->processGameActionUpd(1);
            return;
        }
    } else if (command == backCommand.get() && currentGameMenu != nullptr) {
        if (currentGameMenu == ingameMenu.get()) {
            micro->menuToGame();
            return;
        }

        GameMenu* parentMenu = currentGameMenu->getGameMenu();
        // If there's no parent menu, user is at root - exit the game
        if (parentMenu == nullptr) {
            micro->isGameLoopRunning = false;
        }

        switchToMenu(parentMenu, true);
    }
}

GameMenu* MenuManager::getCurrentMenu()
{
    return currentGameMenu;
}

void MenuManager::switchToMenu(GameMenu* menu, bool skipSelectionReset)
{
    micro->gameCanvas->removeCommand(backCommand.get());
    if (menu != mainMenu.get() && menu != finishedTrackMenu.get() && menu != nullptr) {
        micro->gameCanvas->addCommand(backCommand.get());
    }

    if (menu == highscoreMenu.get()) {
        highscoreLeagueViewIndex = leagueSetting->getCurrentOptionPos();
        refreshHighscoreDisplay(highscoreLeagueViewIndex);
    } else if (menu == finishedTrackMenu.get()) {
        char* newName = enterNameMenu->getStrArr();
        for (int i = 0; i < 3; ++i) {
            playerName[i] = newName[i];
        }
        playerName[3] = '\0';
        nameEntrySetting->setText("Name - " + std::string(playerName.data()));
    } else if (menu == playMenu.get()) {
        // Save track selection if coming from track selection menu
        if (currentGameMenu == trackSetting->getCurrentMenu()) {
            lastSelectedTrackPerLevel[levelSetting->getCurrentOptionPos()] = trackSetting->getCurrentOptionPos();
        }
        trackSetting->setOptionsList(micro->levelLoader->trackNames[levelSetting->getCurrentOptionPos()]);

        trackSetting->setAvailableOptions(maxUnlockedTracksPerLevel[levelSetting->getCurrentOptionPos()]);
        trackSetting->setCurentOptionPos(lastSelectedTrackPerLevel[levelSetting->getCurrentOptionPos()]);
    }

    if (menu == mainMenu.get() || menu == playMenu.get()) {
        micro->gamePhysics->enableGenerateInputAI();
    }

    currentGameMenu = menu;
    if (currentGameMenu != nullptr && !skipSelectionReset) {
        currentGameMenu->resetToFirstItem();
    }

    isMenuRenderingBlocked = false;
}

void MenuManager::refreshHighscoreDisplay(int leagueIndex)
{
    highscoreMenu->clearVector();
    highscoreMenuTextRenders.clear();
    recordManager->openRecordStore(levelSetting->getCurrentOptionPos(), trackSetting->getCurrentOptionPos());
    highscoreMenuTextRenders.push_back(std::make_unique<TextRender>(micro->levelLoader->getName(levelSetting->getCurrentOptionPos(), trackSetting->getCurrentOptionPos()), micro));
    highscoreMenu->addMenuElement(highscoreMenuTextRenders.back().get());
    highscoreMenuTextRenders.push_back(std::make_unique<TextRender>("LEAGUE: " + leagueSetting->getOptionsList()[leagueIndex], micro));
    highscoreMenu->addMenuElement(highscoreMenuTextRenders.back().get());
    std::vector<std::string> recordDescriptions = recordManager->getRecordDescription(leagueIndex);

    for (std::size_t i = 0; i < recordDescriptions.size(); ++i) {
        if (recordDescriptions[i] != "") {
            highscoreMenuTextRenders.push_back(std::make_unique<TextRender>(std::to_string(i + 1) + "." + recordDescriptions[i], micro));
            TextRender* recordText = highscoreMenuTextRenders.back().get();
            recordText->setDx(GameCanvas::spriteSizeX[5] + 1);
            if (i == 0) {
                recordText->setDrawSprite(true, 5);
            } else if (i == 1) {
                recordText->setDrawSprite(true, 6);
            } else if (i == 2) {
                recordText->setDrawSprite(true, 7);
            }

            highscoreMenu->addMenuElement(recordText);
        }
    }

    recordManager->closeRecordStore();
    if (recordDescriptions[0] == "") {
        highscoreMenuTextRenders.push_back(std::make_unique<TextRender>("No Highscores", micro));
        highscoreMenu->addMenuElement(highscoreMenuTextRenders.back().get());
    }

    highscoreMenu->addMenuElement(backSetting.get());
}

/* synchronized */ void MenuManager::saveStateAndCloseRecordStore()
{
    if (isRecordStoreOpened) {
        saveSettingsToBuffer();

        try {
            recordStore->closeRecordStore();
            isRecordStoreOpened = false;
        } catch (RecordStoreException& e) {
        }
    }

    currentGameMenu = nullptr;
}

void MenuManager::saveSettingsToBuffer()
{
    // Copy player name to buffer (indices 16-18)
    savePlayerNameToBuffer(16, playerName.data());

    // Save all settings to the 19-byte buffer
    setSavedStateValue(0, (int8_t)perspectiveSetting->getCurrentOptionPos());
    setSavedStateValue(1, (int8_t)shadowsSetting->getCurrentOptionPos());
    setSavedStateValue(2, (int8_t)driverSpriteSetting->getCurrentOptionPos());
    setSavedStateValue(3, (int8_t)bikeSpriteSetting->getCurrentOptionPos());
    setSavedStateValue(14, (int8_t)inputSetting->getCurrentOptionPos());
    setSavedStateValue(4, (int8_t)lookAheadSetting->getCurrentOptionPos());
    setSavedStateValue(5, (int8_t)leagueSetting->getMaxAvailableOptionPos());
    setSavedStateValue(6, (int8_t)levelSetting->getMaxAvailableOptionPos());
    setSavedStateValue(10, (int8_t)levelSetting->getCurrentOptionPos());
    setSavedStateValue(11, (int8_t)trackSetting->getCurrentOptionPos());
    setSavedStateValue(12, (int8_t)leagueSetting->getCurrentOptionPos());

    for (int i = 0; i < 3; ++i) {
        setSavedStateValue(7 + i, maxUnlockedTracksPerLevel[i]);
    }

    if (savedStateRecordId == -1) {
        try {
            savedStateRecordId = recordStore->addRecord(savedStateBuffer, 0, 19);
        } catch (RecordStoreNotOpenException& e) {
        } catch (RecordStoreException& e) {
        }
    } else {
        try {
            recordStore->setRecord(savedStateRecordId, savedStateBuffer, 0, 19);
        } catch (RecordStoreNotOpenException& e) {
        } catch (RecordStoreException& e) {
        }
    }
}

void MenuManager::runAlertThread()
{
    // TODO: Thread entry point for alert display
    // if (alert != nullptr) {
    //     Display.getDisplay(micro).setCurrent(alert);
    // }
}

void MenuManager::showAlert(const std::string& title, const std::string& message, Image* image)
{
    (void)title;
    (void)message;
    (void)image;
    // TODO: Display alert dialog
    // alert = new Alert(title, message, image, AlertType.INFO);
    // alert.setTimeout(4000);
    // (new Thread(this)).start();
}

void MenuManager::handleMenuSelection(IGameMenuElement* element)
{
    if (element == startTask.get()) {
        if (levelSetting->getCurrentOptionPos() <= levelSetting->getMaxAvailableOptionPos() && trackSetting->getCurrentOptionPos() <= trackSetting->getMaxAvailableOptionPos() && leagueSetting->getCurrentOptionPos() <= leagueSetting->getMaxAvailableOptionPos()) {
            micro->gamePhysics->disableGenerateInputAI();
            micro->levelLoader->loadTrack(levelSetting->getCurrentOptionPos(), trackSetting->getCurrentOptionPos());
            micro->gamePhysics->setMotoLeague(leagueSetting->getCurrentOptionPos());
            shouldStartRaceImmediately = true;
            micro->menuToGame();
        } else {
            showAlert("GDTR", "Complete more tracks to unlock this track/league combo.", nullptr);
        }
    } else if (element == perspectiveSetting.get()) {
        micro->gamePhysics->invertYPositions(perspectiveSetting->getCurrentOptionPos() == 0);
        LevelLoader::isEnabledPerspective = perspectiveSetting->getCurrentOptionPos() == 0;
    } else if (element == shadowsSetting.get()) {
        LevelLoader::isEnabledShadows = shadowsSetting->getCurrentOptionPos() == 0;
    } else {
        if (element == driverSpriteSetting.get()) {
            if (driverSpriteSetting->checkAndClearSelectionFlag()) {
                driverSpriteSetting->setCurentOptionPos(driverSpriteSetting->getCurrentOptionPos() + 1);
                return;
            }
        } else if (element == bikeSpriteSetting.get()) {
            if (bikeSpriteSetting->checkAndClearSelectionFlag()) {
                bikeSpriteSetting->setCurentOptionPos(bikeSpriteSetting->getCurrentOptionPos() + 1);
                return;
            }
        } else {
            if (element == inputSetting.get()) {
                if (inputSetting->checkAndClearSelectionFlag()) {
                    inputSetting->setCurentOptionPos(inputSetting->getCurrentOptionPos() + 1);
                }

                micro->gameCanvas->setInputConfigIndex(inputSetting->getCurrentOptionPos());
                return;
            }

            if (element == lookAheadSetting.get()) {
                micro->gamePhysics->setEnableLookAhead(lookAheadSetting->getCurrentOptionPos() == 0);
                return;
            }

            if (element == confirmYesSetting.get()) {
                if (currentGameMenu == confirmClearHighscoresMenu.get()) {
                    recordManager->deleteRecordStores();
                    showAlert("Cleared", "Highscores have been cleared", nullptr);
                } else if (currentGameMenu == confirmFullResetMenu.get()) {
                    performFullReset();
                    showAlert("Reset", "Master reset. Application will be closed.", nullptr);
                }

                switchToMenu(currentGameMenu->getGameMenu(), false);
                return;
            }

            if (element == confirmNoSetting.get()) {
                switchToMenu(currentGameMenu->getGameMenu(), false);
                return;
            }

            if (element == backSetting.get()) {
                switchToMenu(currentGameMenu->getGameMenu(), true);
                return;
            }

            if (element == playMenuSetting.get()) {
                levelSetting->setCurentOptionPos(savedLevelBeforeMenu);
                trackSetting->setAvailableOptions(maxUnlockedTracksPerLevel[savedLevelBeforeMenu]);
                trackSetting->setCurentOptionPos(savedTrackBeforeMenu);
                switchToMenu(currentGameMenu->getGameMenu(), false);
                return;
            }

            if (element == goToMainSetting.get()) {
                switchToMenu(mainMenu.get(), false);
                return;
            }

            if (element == exitGameSetting.get()) {
                // User wants to exit the game - signal the game loop to stop
                micro->isGameLoopRunning = false;
                switchToMenu(currentGameMenu->getGameMenu(), false);
                return;
            }

            if (element == restartTrackSetting.get()) {
                if (leagueSetting->getCurrentOptionPos() <= leagueSetting->getMaxAvailableOptionPos()) {
                    levelSetting->setCurentOptionPos(savedLevelBeforeMenu);
                    trackSetting->setAvailableOptions(maxUnlockedTracksPerLevel[savedLevelBeforeMenu]);
                    trackSetting->setCurentOptionPos(savedTrackBeforeMenu);
                    micro->gamePhysics->setMotoLeague(leagueSetting->getCurrentOptionPos());
                    shouldStartRaceImmediately = true;
                    micro->menuToGame();
                    return;
                }
            } else {
                if (element == nextTrackSetting.get()) {
                    if (!isAllTracksCompletedAtLevel) {
                        trackSetting->menuElemMethod(2);
                    }

                    micro->levelLoader->loadTrack(levelSetting->getCurrentOptionPos(), trackSetting->getCurrentOptionPos());
                    micro->gamePhysics->setMotoLeague(leagueSetting->getCurrentOptionPos());
                    saveSettingsToBuffer();
                    shouldStartRaceImmediately = true;
                    micro->menuToGame();
                    return;
                }

                if (element == continueSetting.get()) {
                    requestRepaint();
                    micro->menuToGame();
                    return;
                }

                if (element == nameEntrySetting.get()) {
                    enterNameMenu->resetToFirstItem();
                    switchToMenu(enterNameMenu.get(), false);
                    return;
                }

                if (element == okSetting.get()) {
                    saveHighscoreAndShowResults();
                    return;
                }

                if (element == trackSetting.get()) {
                    if (trackSetting->checkAndClearSelectionFlag()) {
                        trackSetting->setAvailableOptions(maxUnlockedTracksPerLevel[levelSetting->getCurrentOptionPos()]);
                        trackSetting->init();
                        trackSelectionParentMenu = trackSetting->getParentGameMenu();
                        switchToMenu(trackSetting->getCurrentMenu(), false);
                        trackSetting->getCurrentMenu()->navigateToItem(trackSetting->getCurrentOptionPos());
                    }

                    lastSelectedTrackPerLevel[levelSetting->getCurrentOptionPos()] = trackSetting->getCurrentOptionPos();
                    return;
                }

                if (element == levelSetting.get()) {
                    if (levelSetting->checkAndClearSelectionFlag()) {
                        levelSelectionMenu = levelSetting->getParentGameMenu();
                        switchToMenu(levelSetting->getCurrentMenu(), false);
                        levelSetting->getCurrentMenu()->navigateToItem(levelSetting->getCurrentOptionPos());
                    }

                    trackSetting->setOptionsList(micro->levelLoader->trackNames[levelSetting->getCurrentOptionPos()]);
                    trackSetting->setAvailableOptions(maxUnlockedTracksPerLevel[levelSetting->getCurrentOptionPos()]);
                    trackSetting->setCurentOptionPos(lastSelectedTrackPerLevel[levelSetting->getCurrentOptionPos()]);
                    trackSetting->init();
                    return;
                }

                if (element == leagueSetting.get() && leagueSetting->checkAndClearSelectionFlag()) {
                    leagueSelectionMenu = leagueSetting->getParentGameMenu();
                    leagueSetting->setParentGameMenu(currentGameMenu);
                    switchToMenu(leagueSetting->getCurrentMenu(), false);
                    leagueSetting->getCurrentMenu()->navigateToItem(leagueSetting->getCurrentOptionPos());
                }
            }
        }
    }
}

int MenuManager::getGraphicsFlags()
{
    // Returns bitfield: bit 0 = bike sprite enabled, bit 1 = driver sprite enabled
    int flags = 0;
    if (driverSpriteSetting->getCurrentOptionPos() == 0) {
        flags |= 2;
    }

    if (bikeSpriteSetting->getCurrentOptionPos() == 0) {
        flags |= 1;
    }

    return flags;
}

void MenuManager::applyGraphicsFlags(int flags)
{
    bikeSpriteSetting->setCurentOptionPos(1);
    driverSpriteSetting->setCurentOptionPos(1);
    if ((flags & 1) > 0) {
        bikeSpriteSetting->setCurentOptionPos(0);
    }

    if ((flags & 2) > 0) {
        driverSpriteSetting->setCurentOptionPos(0);
    }
}

int MenuManager::getSelectedLevel()
{
    return levelSetting->getCurrentOptionPos();
}

int MenuManager::getSelectedTrack()
{
    return trackSetting->getCurrentOptionPos();
}

int MenuManager::getSelectedLeague()
{
    return leagueSetting->getCurrentOptionPos();
}

void MenuManager::setFinishTime(int64_t timeMs)
{
    finishTime = timeMs;
}

std::vector<int8_t> MenuManager::loadPlayerName(int index, int8_t defaultValue)
{
    // Load 3 bytes from saved state buffer starting at index
    switch (index) {
    case 16: {
        std::vector<int8_t> result = std::vector<int8_t>(3);

        for (int i = 0; i < 3; ++i) {
            result[i] = savedStateBuffer[16 + i];
        }

        if (result[0] == -127) {
            result[0] = defaultValue;
        }
        return result;
    }
    default:
        return std::vector<int8_t>();
    }
}

int8_t MenuManager::loadSavedStateValue(int index, int8_t defaultValue)
{
    // Load single byte from saved state, return default if uninitialized (-127)
    return savedStateBuffer[index] == -127 ? defaultValue : savedStateBuffer[index];
}

void MenuManager::savePlayerNameToBuffer(int index, char* name)
{
    // Copy 3-character player name to buffer at specified index
    if (isRecordStoreOpened && index == 16) {
        for (int i = 0; i < 3; ++i) {
            savedStateBuffer[16 + i] = name[i];
        }
    }
}

std::string MenuManager::formatTime(int64_t timeMs)
{
    // Format milliseconds to MM:SS.cc string
    finishTimeSeconds = (int)(timeMs / 100L);
    finishTimeCentiseconds = (int)(timeMs % 100L);
    std::string formattedTime;
    if (finishTimeSeconds / 60 < 10) {
        formattedTime = " 0" + std::to_string(finishTimeSeconds / 60);
    } else {
        formattedTime = " " + std::to_string(finishTimeSeconds / 60);
    }

    if (finishTimeSeconds % 60 < 10) {
        formattedTime = formattedTime + ":0" + std::to_string(finishTimeSeconds % 60);
    } else {
        formattedTime = formattedTime + ":" + std::to_string(finishTimeSeconds % 60);
    }

    if (finishTimeCentiseconds < 10) {
        formattedTime = formattedTime + ".0" + std::to_string(finishTimeCentiseconds);
    } else {
        formattedTime = formattedTime + "." + std::to_string(finishTimeCentiseconds);
    }

    return formattedTime;
}

void MenuManager::setSavedStateValue(int index, int8_t value)
{
    if (isRecordStoreOpened) {
        savedStateBuffer[index] = value;
    }
}

void MenuManager::performFullReset()
{
    // Reset all settings to default values
    perspectiveSetting->setCurentOptionPos(0);
    shadowsSetting->setCurentOptionPos(0);
    driverSpriteSetting->setCurentOptionPos(0);
    bikeSpriteSetting->setCurentOptionPos(0);
    lookAheadSetting->setCurentOptionPos(0);
    leagueSetting->setCurentOptionPos(0);
    leagueSetting->setAvailableOptions(0);
    levelSetting->setCurentOptionPos(0);
    levelSetting->setAvailableOptions(1);
    trackSetting->setCurentOptionPos(0);

    playerName[0] = 65; // 'A'
    playerName[1] = 65;
    playerName[2] = 65;
    inputSetting->setCurentOptionPos(0);
    maxUnlockedTracksPerLevel[0] = 0;
    maxUnlockedTracksPerLevel[1] = 0;
    maxUnlockedTracksPerLevel[2] = -1;
    maxAvailableLeagues = 0;
    saveSettingsToBuffer();
    recordManager->deleteRecordStores();
}

void MenuManager::removeCommands()
{
    micro->gameCanvas->removeCommand(okCommand.get());
    micro->gameCanvas->removeCommand(backCommand.get());
}

void MenuManager::addCommands()
{
    if (currentGameMenu != mainMenu.get() && currentGameMenu != finishedTrackMenu.get() && currentGameMenu != nullptr) {
        micro->gameCanvas->addCommand(backCommand.get());
    }

    micro->gameCanvas->addCommand(okCommand.get());
}

int MenuManager::countRecordStoresForLevel(int levelIndex)
{
    std::vector<std::string> storeNames = RecordStore::listRecordStores();
    if (recordManager != nullptr && !storeNames.empty()) {
        int count = 0;

        for (std::size_t i = 0; i < storeNames.size(); ++i) {
            if (storeNames[i].find(std::to_string(levelIndex), 0) == 0) {
                ++count;
            }
        }

        return count;
    } else {
        return 0;
    }
}
