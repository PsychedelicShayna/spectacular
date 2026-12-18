/*
    SPDX-FileCopyrightText: 2023 Aleix Pol Gonzalez <aleixpol@kde.org>

    SPDX-License-Identifier: LGPL-2.0-or-later
*/

#pragma once

#include "VideoPlatform.h"
#include <PipeWireRecord>
#include <QFuture>
#include <memory>

class Screencasting;
class ScreencastingStream;

/**
 * The VideoPlatformWayland class uses the org.kde.KWin.ScreenShot2 dbus interface
 * for taking screenshots of screens and windows.
 */
class VideoPlatformWayland final : public VideoPlatform
{
    Q_OBJECT

public:
    VideoPlatformWayland(QObject *parent = nullptr);
    ~VideoPlatformWayland() override;

    RecordingModes supportedRecordingModes() const override;
    Formats supportedFormats() const override;
    void startRecording(const QUrl &fileUrl, RecordingMode recordingMode, const QVariantMap &options, bool includePointer) override;
    void finishRecording() override;

    Format formatForEncoder(PipeWireBaseEncodedStream::Encoder encoder) const;
    PipeWireBaseEncodedStream::Encoder encoderForFormat(Format format) const;

protected:
    void timerEvent(QTimerEvent *event) override;

private:
    void initialize();
    void recorderStateChanged();
    void releaseStream();
    void abortRecording(RecordingState state);
    bool configureOutput(const QUrl &fileUrl, const QVariantMap &options);
    bool mkDirPath(const QUrl &fileUrl);
    void selectAndRecord(const QUrl &fileUrl, RecordingMode recordingMode, bool includePointer);

    Screencasting *const m_screencasting;
    ScreencastingStream *m_activeStream = nullptr;
    quint64 m_streamGeneration = 0;
    bool m_selectionPending = false;
    // PipeWire still reports Idle while its producer thread is starting.
    enum class ProducerState { Inactive, Starting, Started };
    ProducerState m_producerState = ProducerState::Inactive;
    // Set once the user stops; the stream may then close while the recorder finishes writing.
    bool m_stopRequested = false;
    std::unique_ptr<PipeWireRecord> m_recorder;
    QFuture<void> m_recorderFuture;
    int m_frameBytes;
    QBasicTimer m_memoryTimer;
};
