#pragma once

#include <QList>
#include <QObject>
#include <QUrl>

// Adapted from Omacut (https://github.com/omacom/omacut), MIT License,
// Copyright (c) 2026 David Heinemeier Hansson.
class FilePicker : public QObject {
    Q_OBJECT

public:
    explicit FilePicker(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~FilePicker() = default;

    virtual void openConfigs() = 0;
    virtual void saveConfig(const QString &suggestedName) = 0;

signals:
    void openSelected(const QList<QUrl> &urls);
    void saveSelected(const QUrl &url);
    void failed(const QString &message);
};
