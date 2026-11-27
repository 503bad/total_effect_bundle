/*
 * Total Effect Bundle - an OBS audio source as the "microphone" of the
 * embedded StreamView editor.
 *
 * OBS's browser (CEF) refuses getUserMedia, so transcription could not start
 * in the editor docked in OBS. Instead the editor page (see
 * data/editor-bridge.js) asks the plugin for audio: this captures an OBS audio
 * source (Mic/Aux etc.), downmixes and resamples it to 16 kHz mono float, and
 * hands it out in chunks that the dock forwards into the page, where the
 * editor's own capture pipeline (level meter, gain, upload) takes over.
 */
#pragma once

#include <QByteArray>
#include <QJsonArray>
#include <QString>

#include <mutex>

struct obs_source;
struct obs_weak_source;
struct audio_data;
struct audio_resampler;

namespace teb {

class ObsMic {
public:
	static ObsMic &instance();

	/* [{id, label}] of the OBS sources that output audio; "default" first. */
	QJsonArray list() const;
	/* id: "default" or "obs:<source uuid>". */
	bool start(const QString &id);
	void stop();
	bool active() const { return src_ != nullptr; }
	QString currentName() const { return name_; }
	/* Samples (float32, 16 kHz mono) captured since the last call. */
	QByteArray take();

private:
	ObsMic() = default;
	static void onAudio(void *param, struct obs_source *source, const struct audio_data *audio, bool muted);
	struct obs_source *resolve(const QString &id) const;

	std::mutex mutex_;
	QByteArray buf_;
	struct obs_source *src_ = nullptr; // owned ref while capturing
	struct audio_resampler *rs_ = nullptr;
	QString name_;
};

} // namespace teb
