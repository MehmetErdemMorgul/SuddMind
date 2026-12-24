#ifndef SESSION_MANAGER_H
#define SESSION_MANAGER_H

#include <Arduino.h>

enum class SessionState {
    IDLE,
    ACTIVE,
    WARNING,
    FINISHED
};

class SessionManager {

private:
    SessionState currentState = SessionState::IDLE;

    unsigned long startTime = 0;
    unsigned long finalDuration = 0;

    int warningCount = 0;

public:
    bool start();
    bool warning();
    bool resume();
    bool finish();
    bool reset();

    unsigned long getDuration() const;
    int getWarningCount() const;
    SessionState getState() const;
};

#endif