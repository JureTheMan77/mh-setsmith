#ifndef SETSMITH_NOTES_LABEL_H
#define SETSMITH_NOTES_LABEL_H

#include <vector>

#include <QColor>
#include <QWidget>

// the notes of a hunting horn or of a song
class notes_label : public QWidget {
    Q_OBJECT

private:
    std::vector<QColor> notes;

protected:
    void paintEvent(QPaintEvent* event) override;

public:
    notes_label(std::vector<QColor> notes, QWidget* parent);
};

#endif //SETSMITH_NOTES_LABEL_H
