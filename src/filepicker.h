// Adapted from Omacut, Copyright (c) 2026 David Heinemeier Hansson (MIT).
#pragma once

#include <QObject>
#include <QUrl>

class FilePicker : public QObject {
    Q_OBJECT

public:
    explicit FilePicker(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~FilePicker() = default;

    Q_INVOKABLE virtual void openPicture() = 0;

signals:
    void openSelected(const QUrl &url);
    void failed(const QString &message);
};
