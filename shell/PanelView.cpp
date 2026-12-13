// SPDX-License-Identifier: GPL-3.0-or-later

#include "PanelView.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFocusEvent>
#include <QMimeData>
#include <QUrl>
#include <QWheelEvent>

#include "PanelLink.h"
#include "panel_link.h"

namespace {

// Qt key to USB HID keyboard usage (usage page 7). 0: no usage.
quint32 hidUsage(int key) {
  if (key >= Qt::Key_A && key <= Qt::Key_Z) return 0x04 + static_cast<quint32>(key - Qt::Key_A);
  if (key >= Qt::Key_1 && key <= Qt::Key_9) return 0x1E + static_cast<quint32>(key - Qt::Key_1);
  if (key >= Qt::Key_F1 && key <= Qt::Key_F12) return 0x3A + static_cast<quint32>(key - Qt::Key_F1);
  switch (key) {
    case Qt::Key_0: return 0x27;
    case Qt::Key_Return: case Qt::Key_Enter: return 0x28;
    case Qt::Key_Escape: return 0x29;
    case Qt::Key_Backspace: return 0x2A;
    case Qt::Key_Tab: return 0x2B;
    case Qt::Key_Backtab: return 0x2B;  // Tab with Shift, which Qt gives its own name
    case Qt::Key_Space: return 0x2C;
    case Qt::Key_Minus: return 0x2D;
    case Qt::Key_Equal: return 0x2E;
    case Qt::Key_BracketLeft: return 0x2F;
    case Qt::Key_BracketRight: return 0x30;
    case Qt::Key_Backslash: return 0x31;
    case Qt::Key_Semicolon: return 0x33;
    case Qt::Key_Apostrophe: return 0x34;
    case Qt::Key_QuoteLeft: return 0x35;
    case Qt::Key_Comma: return 0x36;
    case Qt::Key_Period: return 0x37;
    case Qt::Key_Slash: return 0x38;
    case Qt::Key_Delete: return 0x4C;
    case Qt::Key_Home: return 0x4A;
    case Qt::Key_End: return 0x4D;
    case Qt::Key_PageUp: return 0x4B;
    case Qt::Key_PageDown: return 0x4E;
    case Qt::Key_Right: return 0x4F;
    case Qt::Key_Left: return 0x50;
    case Qt::Key_Down: return 0x51;
    case Qt::Key_Up: return 0x52;
    case Qt::Key_Control: return 0xE0;
    case Qt::Key_Shift: return 0xE1;
    case Qt::Key_Alt: return 0xE2;   // Option
    case Qt::Key_Meta: return 0xE3;  // Command
    default: return 0;
  }
}

}  // namespace

PanelView::PanelView(PanelLink* link, QWidget* parent) : QWidget(parent), link_(link) {
  setAcceptDrops(true);
  setFocusPolicy(Qt::StrongFocus);
  setMouseTracking(true);
  setMinimumSize(320, 200);
}

QSize PanelView::sizeHint() const { return image_.isNull() ? QSize(1280, 800) : image_.size(); }

void PanelView::setFrame(const QImage& image) {
  const bool resized = image.size() != image_.size();
  image_ = image;
  if (resized) updateGeometry();
  update();
}

void PanelView::setPower(bool on) {
  on_ = on;
  update();
}

void PanelView::clear() {
  image_ = QImage();
  update();
}

QRectF PanelView::pictureRect() const {
  if (image_.isNull()) return QRectF();
  const QSizeF s = QSizeF(image_.size()).scaled(QSizeF(size()), Qt::KeepAspectRatio);
  return QRectF(QPointF((width() - s.width()) / 2, (height() - s.height()) / 2), s);
}

void PanelView::paintEvent(QPaintEvent*) {
  QPainter p(this);
  p.fillRect(rect(), Qt::black);
  if (image_.isNull()) {
    p.setPen(QColor(160, 160, 160));
    p.drawText(rect(), Qt::AlignCenter, tr("No picture. Start the kernel."));
    return;
  }
  if (!on_) return;
  p.setRenderHint(QPainter::SmoothPixmapTransform);
  p.drawImage(pictureRect(), image_);
}

// The mouse goes to the guest as a position on the picture and the buttons that are down.
// A press that started on the picture keeps the pointer until its release, so a drag can
// leave the picture. Other positions outside the picture are not sent.
void PanelView::pointer(QMouseEvent* e) {
  const QRectF r = pictureRect();
  if (r.isEmpty()) return;
  quint32 buttons = 0;
  if (e->buttons() & Qt::LeftButton) buttons |= kPointerLeft;
  if (e->buttons() & Qt::RightButton) buttons |= kPointerRight;
  if (e->buttons() & Qt::MiddleButton) buttons |= kPointerMiddle;
  const QPointF pos = e->position();
  const bool on = r.contains(pos);
  if (!on && !(inside_ && buttons)) {
    inside_ = false;
    return;
  }
  inside_ = true;
  const float x = static_cast<float>(qBound(0.0, (pos.x() - r.x()) / r.width(), 1.0));
  const float y = static_cast<float>(qBound(0.0, (pos.y() - r.y()) / r.height(), 1.0));
  link_->sendPointer(x, y, buttons);
}

void PanelView::mousePressEvent(QMouseEvent* e) {
  setFocus();
  pointer(e);
}

void PanelView::mouseMoveEvent(QMouseEvent* e) { pointer(e); }

void PanelView::mouseReleaseEvent(QMouseEvent* e) { pointer(e); }

void PanelView::wheelEvent(QWheelEvent* e) {
  // One wheel notch (120 units) is 10 scroll units. Positive scrolls down, as the link says.
  link_->sendWheel(static_cast<float>(-e->angleDelta().y()) / 12.0f);
}

void PanelView::key(QKeyEvent* e, bool down) {
  if (e->isAutoRepeat()) return;  // the guest makes its own repeats
  const quint32 usage = hidUsage(e->key());
  if (!usage) return;
  if (down) keysDown_.insert(usage);
  else keysDown_.remove(usage);
  link_->sendKey(0x07, usage, down);
}

// The window gets no release event for a key that the user lets go after the focus went to
// another window (Alt of Alt-Tab, for example). The guest then held the key as pressed: its
// Option key stayed down and each typed letter gave a special character. So each key that is
// down goes up when the focus leaves.
void PanelView::focusOutEvent(QFocusEvent* e) {
  for (const quint32 usage : std::as_const(keysDown_)) link_->sendKey(0x07, usage, false);
  keysDown_.clear();
  QWidget::focusOutEvent(e);
}

// Qt uses Tab and Shift-Tab to move the focus to the next widget, and a widget that agrees
// never gets the key. The guest needs it: the shell completes a name with Tab. So the
// picture keeps the focus, and Qt then gives the key to keyPressEvent.
bool PanelView::focusNextPrevChild(bool) { return false; }

void PanelView::keyPressEvent(QKeyEvent* e) { key(e, true); }
void PanelView::keyReleaseEvent(QKeyEvent* e) { key(e, false); }

// Files that the user drags from the desktop of the host onto the picture. The window
// copies them into the system (MainWindow::dropFiles).
namespace {
QStringList localFiles(const QMimeData* data) {
  QStringList paths;
  if (!data->hasUrls()) return paths;
  for (const QUrl& url : data->urls())
    if (url.isLocalFile()) paths << url.toLocalFile();
  return paths;
}
}  // namespace

void PanelView::dragEnterEvent(QDragEnterEvent* e) {
  if (!localFiles(e->mimeData()).isEmpty()) {
    e->setDropAction(Qt::CopyAction);
    e->accept();
  }
}

void PanelView::dragMoveEvent(QDragMoveEvent* e) {
  if (!localFiles(e->mimeData()).isEmpty()) {
    e->setDropAction(Qt::CopyAction);
    e->accept();
  }
}

void PanelView::dropEvent(QDropEvent* e) {
  const QStringList paths = localFiles(e->mimeData());
  if (paths.isEmpty()) return;
  e->setDropAction(Qt::CopyAction);
  e->accept();
  emit filesDropped(paths);
}
