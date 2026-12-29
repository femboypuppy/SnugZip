// Preview.h : the sidebar that shows the selected file

#pragma once

#include <QIcon>
#include <QProcess>
#include <QTemporaryDir>
#include <QWidget>

#include <functional>
#include <memory>

class QLabel;
class QPlainTextEdit;
class QPushButton;
class QScrollArea;
class QStackedWidget;
class Pages;

class Preview: public QWidget
{
public:
  explicit Preview(QWidget *parent = nullptr);
  ~Preview() override;

  void clear(); // stops all work and sound, and shows nothing
  void describe(const QIcon &icon, const QString &name, const QString &details); // the lines at the bottom
  void showFile(const QString &archive, const QString &path, const QString &password, qint64 size);
  void showLocked(std::function<void()> unlock); // a button for a file that needs the password

private:
  enum class Kind { Picture, Pdf, Sound, Text };

  QStackedWidget *_pages;
  QLabel *_message, *_icon, *_name, *_details;
  QPlainTextEdit *_text;
  Pages *_pictures;
  QScrollArea *_scroll;
  QPushButton *_play, *_unlock;
  QWidget *_sound, *_locked;
  std::function<void()> _onUnlock;

  QProcess *_process = nullptr; // snugz or pdftoppm
  QProcess *_player = nullptr;
  std::unique_ptr<QTemporaryDir> _folder;
  QString _soundFile;
  QByteArray _data;

  void showMessage(const QString &text);
  void showText();
  void showData(Kind kind, const QString &suffix);
  void showPages(const QList<QImage> &images, bool fromPdf);
  void drawPdf(const QString &file);
  void play();
  static void stop(QProcess *&process);
};
