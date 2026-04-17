#pragma once

#include <vector>
#include <string>
#include <memory>
#include <array>

#include "IMenuManager.h"
#include "TextRender.h"
#include "SettingsStringRender.h"

class Micro;
class RecordManager;
class Command;
class GameMenu;
class PhysicsElemOrMenuItem;
class SettingsStringRender;
class RecordStore;
class Image;
class Graphics;
class Displayable;
class IGameMenuElement;

class MenuManager : public IMenuManager {
private:
    // Saved state buffer (19 bytes) - see initPart case 2 for layout
    std::vector<int8_t> savedStateBuffer;
    Micro* micro; // Non-owning reference
    std::unique_ptr<RecordManager> recordManager; // Owned by MenuManager
    std::unique_ptr<Command> okCommand;
    std::unique_ptr<Command> backCommand;
    // Main menu screens
    std::unique_ptr<GameMenu> mainMenu;
    std::unique_ptr<GameMenu> playMenu;
    std::unique_ptr<GameMenu> optionsMenu;
    std::unique_ptr<GameMenu> aboutMenu;
    std::unique_ptr<GameMenu> helpMenu;
    std::unique_ptr<GameMenu> confirmClearHighscoresMenu;
    std::unique_ptr<GameMenu> confirmFullResetMenu;
    std::unique_ptr<GameMenu> finishedTrackMenu;
    std::unique_ptr<GameMenu> ingameMenu;
    // Menu navigation elements
    std::unique_ptr<PhysicsElemOrMenuItem> playMenuTask;
    std::unique_ptr<PhysicsElemOrMenuItem> optionsTask;
    std::unique_ptr<PhysicsElemOrMenuItem> helpTask;
    std::unique_ptr<SettingsStringRender> levelSetting;
    GameMenu* levelSelectionMenu; // Non-owning reference (temporary)
    std::unique_ptr<SettingsStringRender> trackSetting;
    // Parent menu when track selection is active
    GameMenu* trackSelectionParentMenu; // Non-owning reference
    std::unique_ptr<SettingsStringRender> leagueSetting;
    GameMenu* leagueSelectionMenu; // Non-owning reference (temporary)
    std::unique_ptr<GameMenu> highscoreMenu;
    std::unique_ptr<PhysicsElemOrMenuItem> highscoreTask;
    std::unique_ptr<SettingsStringRender> startTask;
    std::unique_ptr<SettingsStringRender> perspectiveSetting;
    std::unique_ptr<SettingsStringRender> shadowsSetting;
    std::unique_ptr<SettingsStringRender> driverSpriteSetting;
    std::unique_ptr<SettingsStringRender> bikeSpriteSetting;
    std::unique_ptr<SettingsStringRender> inputSetting;
    std::unique_ptr<SettingsStringRender> lookAheadSetting;
    std::unique_ptr<PhysicsElemOrMenuItem> clearHighscoreTask;
    std::unique_ptr<PhysicsElemOrMenuItem> fullResetTask;
    std::unique_ptr<SettingsStringRender> confirmYesSetting;
    std::unique_ptr<SettingsStringRender> confirmNoSetting;
    std::unique_ptr<PhysicsElemOrMenuItem> aboutTask;
    std::unique_ptr<GameMenu> helpObjectiveMenu;
    std::unique_ptr<PhysicsElemOrMenuItem> helpObjectiveTask;
    std::unique_ptr<GameMenu> helpKeysMenu;
    std::unique_ptr<PhysicsElemOrMenuItem> helpKeysTask;
    std::unique_ptr<GameMenu> helpUnlockingMenu;
    std::unique_ptr<PhysicsElemOrMenuItem> helpUnlockingTask;
    std::unique_ptr<GameMenu> helpHighscoreDescriptionMenu;
    std::unique_ptr<PhysicsElemOrMenuItem> helpHighscoreTask;
    std::unique_ptr<GameMenu> helpOptionsDescriptionMenu;
    std::unique_ptr<PhysicsElemOrMenuItem> helpOptionsTask;
    std::unique_ptr<GameMenu> enterNameMenu;
    std::unique_ptr<SettingsStringRender> backSetting;
    std::unique_ptr<SettingsStringRender> playMenuSetting;
    std::unique_ptr<SettingsStringRender> continueSetting;
    std::unique_ptr<SettingsStringRender> goToMainSetting;
    std::unique_ptr<SettingsStringRender> exitGameSetting;
    // "Restart: [track name]"
    std::unique_ptr<SettingsStringRender> restartTrackSetting;
    // "Next: [track name]"
    std::unique_ptr<SettingsStringRender> nextTrackSetting;
    // "Ok" for highscore entry
    std::unique_ptr<SettingsStringRender> okSetting;
    // "Name - [player name]"
    std::unique_ptr<SettingsStringRender> nameEntrySetting;
    // Storage for multiline text renders (owned by MenuManager)
    std::vector<std::unique_ptr<TextRender>> multilineTextRenders;
    // Storage for finished track menu text renders (owned by MenuManager)
    std::vector<std::unique_ptr<TextRender>> finishedTrackMenuTextRenders;
    // Storage for highscore menu text renders (owned by MenuManager)
    std::vector<std::unique_ptr<TextRender>> highscoreMenuTextRenders;
    int64_t finishTime;
    // For display formatting
    int finishTimeSeconds;
    // For display formatting
    int finishTimeCentiseconds;
    // Formatted time string (MM:SS.cc)
    std::string finishTimeFormatted;
    // 3-character player name for highscores
    std::array<char, 4> playerName;
    // Array[3]: max unlocked track per level
    char maxUnlockedTracksPerLevel[4];
    std::array<char, 4> defaultPlayerName = { 'A', 'A', 'A', '\0' };
    // Number of unlocked leagues (0-3)
    int8_t maxAvailableLeagues = 0;
    // Number of unlocked levels (1-3)
    int8_t maxAvailableLevels = 0;
    // Last selected track for each level
    std::vector<int> lastSelectedTrackPerLevel = { 0, 0, 0 };
    // Track names by level
    std::vector<std::vector<std::string>> trackNamesByLevel;
    // Current league names
    std::vector<std::string> leagueNames = std::vector<std::string>(3);
    // All 4 league names (including 325cc)
    std::vector<std::string> allLeagueNames;
    // Non-owning reference (owned by RecordStore::opened static map)
    RecordStore* recordStore;
    // Record ID for saved state (typo in original: "recorc")
    int savedStateRecordId = -1;
    bool isRecordStoreOpened;
    // raster.png
    std::unique_ptr<Image> menuBackgroundImage;
    // Clickable link to codebrew.se
    std::unique_ptr<TextRender> codebrewLinkText;
    int savedLevelBeforeMenu = 0;
    int savedTrackBeforeMenu = 0;
    bool isAllTracksCompletedAtLevel = false;
    // Flag to start race without menu interaction
    bool shouldStartRaceImmediately = false;
    // Level display names
    std::vector<std::string> levelNames = { "Easy", "Medium", "Pro" };
    int64_t menuLoopStartTime = 0L;
    int8_t perspectiveDisabled = 0;
    int8_t shadowsDisabled = 0;
    int8_t driverSpriteDisabled = 0;
    int8_t bikeSpriteDisabled = 0;
    // Selected input method (0-2)
    int8_t inputMethod = 0;
    int8_t lookAheadDisabled = 0;
    int8_t lastSelectedTrack = 0;
    int8_t lastSelectedLevel = 0;
    int8_t lastSelectedLeague = 0;
    int8_t unknownGraphicsSetting = 0; // Graphics setting passed to setInputConfigEnabled
    int8_t unknownSetting15 = 0; // Unknown setting from save index 15
    std::vector<std::string> onOffOptions; // {"On", "Off"}
    // {"Keyset 1", "Keyset 2", "Keyset 3"}
    std::vector<std::string> inputMethodNames;
    // Empty text for help menu separators
    std::unique_ptr<TextRender> helpSeparatorText;
    // Alert alert = nullptr; // TODO

    void addMultilineTextToMenu(GameMenu* menu, const std::string& text);
    void saveHighscoreAndShowResults();
    void tileBackgroundImage(Graphics* graphics);
    void processNonFireKey(int keyCode);
    std::vector<int8_t> loadPlayerName(int index, int8_t defaultValue);
    int8_t loadSavedStateValue(int index, int8_t defaultValue);
    void savePlayerNameToBuffer(int index, char* name);
    std::string formatTime(int64_t timeMs);
    void setSavedStateValue(int index, int8_t value);
    void performFullReset();
    int countRecordStoresForLevel(int levelIndex);

public:
    GameMenu* currentGameMenu; // Non-owning pointer to currently active menu
    // Currently viewed league in highscore screen
    int highscoreLeagueViewIndex = 0;
    // Prevents menu rendering over game
    bool isMenuRenderingBlocked = false;

    MenuManager(Micro* micro);
    ~MenuManager();
    // Initialize in phases 1-7
    void initializePhase(int phase);
    // Returns and clears shouldStartRaceImmediately
    bool consumeShouldStartRaceFlag();
    void requestRepaint();
    int getCanvasHeight();
    int getCanvasWidth();
    // 0=main, 1=ingame, 2=finished
    void runMenuLoop(int menuType);
    void handleCommand(Command* command, Displayable* displayable);
    GameMenu* getCurrentMenu();
    void switchToMenu(GameMenu* menu, bool skipSelectionReset);
    void refreshHighscoreDisplay(int leagueIndex);
    /* synchronized */ void saveStateAndCloseRecordStore();
    void saveSettingsToBuffer();
    void runAlertThread(); // TODO: Thread entry point for alert display
    void showAlert(const std::string& title, const std::string& message, Image* image);
    void handleMenuSelection(IGameMenuElement* element);
    // Bitfield: bit 0=bike sprite, bit 1=driver sprite
    int getGraphicsFlags();
    void applyGraphicsFlags(int flags);
    int getSelectedLevel();
    int getSelectedTrack();
    int getSelectedLeague();
    void setFinishTime(int64_t timeMs);
    void removeCommands();
    void addCommands();
    /* synchronized */ void renderMenuOverGame(Graphics* graphics);
    void processKey(int keyCode);
};
