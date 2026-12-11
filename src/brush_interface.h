#ifndef BRUSHINTERFACE_H
#define BRUSHINTERFACE_H

#include "src/processor_interface.h"

#include <QObject>
#include <QtPlugin>

QT_BEGIN_NAMESPACE
class QImage;
class QPainter;
class QWidget;
class QPainterPath;
class QPoint;
class QRect;
QT_END_NAMESPACE

class BrushInterface
{
public:
  virtual void mousePress(const QPoint &pos) = 0;
  virtual void mouseMove(const QPoint &oldPos, const QPoint &newPos) = 0;
  virtual void mouseRelease(const QPoint &pos) = 0;
  virtual void setPressure(float pressure) = 0;
  virtual bool get_selected() = 0;
  virtual void set_selected(bool s) = 0;
  virtual QWidget *loadGUI(QWidget *parent = nullptr) = 0;
  virtual void setProcessor(ProcessorInterface *processor) = 0;
  virtual QString getIcon() = 0;
  virtual QString getName() = 0;
  virtual QImage getBrushSprite() = 0;
  virtual QObject *getObject() = 0;

signals:
  void selected_changed(BrushInterface *brush);
};

#define BrushInterface_iid "org.azagaya.laigter.plugins.BrushInterface/4.0"

#define LAIGTER_PLUGIN_API 4

Q_DECLARE_INTERFACE(BrushInterface, BrushInterface_iid)

#endif // BRUSHINTERFACE_H
