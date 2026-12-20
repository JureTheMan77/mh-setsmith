#ifndef SETSMITH_RECOLOURABLE_H
#define SETSMITH_RECOLOURABLE_H

// a widget that sets colours of its own and sets them again from a new palette
class recolourable {
public:
    virtual ~recolourable() = default;

    virtual void refresh_colours() = 0;
};

#endif //SETSMITH_RECOLOURABLE_H
