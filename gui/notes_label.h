#ifndef SETSMITH_NOTES_LABEL_H
#define SETSMITH_NOTES_LABEL_H

#include <memory>
#include <vector>

#include <QColor>
#include <QWidget>

class game_icons;

// the notes of a hunting horn or of a song
class notes_label : public QWidget {
    Q_OBJECT

private:
    std::vector<QColor> notes;
    std::shared_ptr<const game_icons> icons;

protected:
    void paintEvent(QPaintEvent* event) override;

public:
    notes_label(std::vector<QColor> notes, std::shared_ptr<const game_icons> icons, QWidget* parent);
};

#endif //SETSMITH_NOTES_LABEL_H
