#include "SessionManager.h"

bool SessionManager::start() {

    if (currentState != SessionState::IDLE &&
        currentState != SessionState::FINISHED) {

        return false;
    }

    startTime = millis();
    finalDuration = 0;
    warningCount = 0;

    currentState = SessionState::ACTIVE;

    return true;
}

bool SessionManager::warning() {

    if (currentState != SessionState::ACTIVE) {
        return false;
    }

    warningCount++;

    currentState = SessionState::WARNING;

    return true;
}

bool SessionManager::resume() {

    if (currentState != SessionState::WARNING) {
        return false;
    }

    currentState = SessionState::ACTIVE;

    return true;
}

bool SessionManager::finish() {

    if (currentState != SessionState::ACTIVE &&
        currentState != SessionState::WARNING) {

        return false;
    }

    finalDuration = millis() - startTime;

    currentState = SessionState::FINISHED;

    return true;
}

bool SessionManager::reset() {

    startTime = 0;
    finalDuration = 0;
    warningCount = 0;

    currentState = SessionState::IDLE;

    return true;
}

unsigned long SessionManager::getDuration() const {

    if (currentState == SessionState::ACTIVE ||
        currentState == SessionState::WARNING) {

        return millis() - startTime;
    }

    return finalDuration;
}

int SessionManager::getWarningCount() const {

    return warningCount;
}

SessionState SessionManager::getState() const {

    return currentState;
}