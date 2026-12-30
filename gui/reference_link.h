//
// Icon and name of a thing in the reference, a click opens it
//

#ifndef SETSMITH_REFERENCE_LINK_H
#define SETSMITH_REFERENCE_LINK_H

#include <QString>
#include <QWidget>

#include "recolourable.h"
#include "reference/reference_subject.h"
#include "reference_data.h"
#include "thing_look.h"

class reference_link : public QWidget, public recolourable {
    Q_OBJECT

private:
    user_data::reference_subject subject;
    thing_look look;

protected:
    void paintEvent(QPaintEvent* event) override;
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

public:
    static constexpr int ICON_SIZE = 16;

    reference_link(const reference_data& data, const user_data::reference_subject& subject, QWidget* parent);

    [[nodiscard]] const user_data::reference_subject& get_subject() const {
        return subject;
    }

    [[nodiscard]] const QString& get_name() const {
        return look.get_name();
    }

    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;

    // where the name is drawn, cut when it is longer
    [[nodiscard]] QRect name_place() const;

    void refresh_colours() override;

Q_SIGNALS:
    void clicked(const user_data::reference_subject& subject);
};

#endif //SETSMITH_REFERENCE_LINK_H
