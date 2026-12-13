// SPDX-License-Identifier: GPL-3.0-or-later

// The screen of the guest: draws the frames of the panel link and turns the mouse and the
// keyboard into the link's input messages.
#pragma once
#include <QImage>
#include <QSet>
#include <QStringList>
#include <QWidget>

class PanelLink;

class QDragEnterEvent;
class QDragMoveEvent;
class QDropEvent;

class PanelView : public QWidget {
  Q_OBJECT
 public:
  explicit PanelView(PanelLink* link, QWidget* parent = nullptr);
  void setFrame(const QImage& image);
  void setPower(bool on);
  void clear();
  QSize sizeHint() const override;

 signals:
  // Files of the host that the user dropped on the picture.
  void filesDropped(const QStringList& paths);

 protected:
  void dragEnterEvent(QDragEnterEvent*) override;
  void dragMoveEvent(QDragMoveEvent*) override;
  void dropEvent(QDropEvent*) override;
  void paintEvent(QPaintEvent*) override;
  void mousePressEvent(QMouseEvent*) override;
  void mouseMoveEvent(QMouseEvent*) override;
  void mouseReleaseEvent(QMouseEvent*) override;
  void wheelEvent(QWheelEvent*) override;
  void keyPressEvent(QKeyEvent*) override;
  void keyReleaseEvent(QKeyEvent*) override;
  void focusOutEvent(QFocusEvent*) override;
  bool focusNextPrevChild(bool next) override;

 private:
  QRectF pictureRect() const;
  void pointer(QMouseEvent* event);
  void key(QKeyEvent* event, bool down);

  PanelLink* link_;
  QImage image_;
  QSet<quint32> keysDown_;  // the usages of the keys that the guest holds as pressed
  bool on_ = true;
  bool inside_ = false;  // the last pointer position was on the picture
};
