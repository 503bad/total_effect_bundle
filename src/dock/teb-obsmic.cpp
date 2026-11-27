#include "teb-obsmic.hpp"

#include <obs-module.h>
#include <media-io/audio-resampler.h>

#include <QJsonObject>
#include <QVector>

#include <algorithm>
#include <cstring>
#include "plugin-support.h"
#include "teb-streamview.hpp"

namespace teb {

namespace {

constexpr int kRate = 16000;           // what the editor's recognizer expects
constexpr int kMaxBytes = kRate * 4 * 3; // keep at most 3 s if nobody reads

bool isMicType(obs_source_t *s)
{
	const char *id = obs_source_get_unversioned_id(s);
	return id && (strstr(id, "input_capture") || strstr(id, "coreaudio_input") || strstr(id, "pulse_input"));
}

struct Entry {
	obs_source_t *src;
	bool mic;
};

/* A browser source showing one of our own StreamView parts / layouts (they can
 * output audio, but nobody wants to transcribe the comment box). */
bool isOwnPart(obs_source_t *s, const QByteArray &base)
{
	if (strcmp(obs_source_get_unversioned_id(s), "browser_source") != 0 || base.isEmpty())
		return false;
	obs_data_t *d = obs_source_get_settings(s);
	const bool own = d && QByteArray(obs_data_get_string(d, "url")).startsWith(base);
	obs_data_release(d);
	return own;
}

QVector<Entry> audioSources()
{
	struct Ctx {
		QVector<Entry> out;
		QByteArray base;
	} ctx;
	ctx.base = StreamView::instance().baseUrl().toUtf8();
	obs_enum_sources(
		[](void *p, obs_source_t *s) {
			auto *c = static_cast<Ctx *>(p);
			if ((obs_source_get_output_flags(s) & OBS_SOURCE_AUDIO) && obs_source_get_name(s) &&
			    !isOwnPart(s, c->base))
				c->out.push_back({s, isMicType(s)});
			return true;
		},
		&ctx);
	QVector<Entry> &out = ctx.out;
	// microphones first, the rest (desktop audio, media, browsers...) after
	std::stable_sort(out.begin(), out.end(), [](const Entry &a, const Entry &b) { return a.mic && !b.mic; });
	return out;
}

} // namespace

ObsMic &ObsMic::instance()
{
	static ObsMic m;
	return m;
}

QJsonArray ObsMic::list() const
{
	QJsonArray arr;
	const QVector<Entry> all = audioSources();
	QString def;
	for (const Entry &e : all)
		if (e.mic) {
			def = QString::fromUtf8(obs_source_get_name(e.src));
			break;
		}
	if (def.isEmpty() && !all.isEmpty())
		def = QString::fromUtf8(obs_source_get_name(all.first().src));
	arr.append(QJsonObject{{"id", "default"}, {"label", def}, {"default", true}});
	for (const Entry &e : all)
		arr.append(QJsonObject{{"id", QStringLiteral("obs:") + QString::fromUtf8(obs_source_get_uuid(e.src))},
				       {"label", QString::fromUtf8(obs_source_get_name(e.src))}});
	return arr;
}

obs_source_t *ObsMic::resolve(const QString &id) const
{
	if (id.startsWith(QStringLiteral("obs:")))
		if (obs_source_t *s = obs_get_source_by_uuid(id.mid(4).toUtf8().constData()))
			return s;
	// "default" (or a source that is gone): the first microphone
	const QVector<Entry> all = audioSources();
	for (const Entry &e : all)
		if (e.mic)
			return obs_source_get_ref(e.src);
	return all.isEmpty() ? nullptr : obs_source_get_ref(all.first().src);
}

bool ObsMic::start(const QString &id)
{
	stop();
	obs_source_t *s = resolve(id);
	if (!s) {
		obs_log(LOG_WARNING, "[asr] no OBS audio source for '%s'", id.toUtf8().constData());
		return false;
	}
	obs_audio_info oai = {};
	obs_get_audio_info(&oai);
	resample_info from = {oai.samples_per_sec, AUDIO_FORMAT_FLOAT_PLANAR, oai.speakers};
	resample_info to = {(uint32_t)kRate, AUDIO_FORMAT_FLOAT, SPEAKERS_MONO};
	{
		std::lock_guard<std::mutex> lk(mutex_);
		rs_ = audio_resampler_create(&to, &from);
		buf_.clear();
	}
	if (!rs_) {
		obs_source_release(s);
		return false;
	}
	src_ = s;
	name_ = QString::fromUtf8(obs_source_get_name(s));
	obs_source_add_audio_capture_callback(src_, onAudio, this);
	obs_log(LOG_INFO, "[asr] capturing OBS audio source '%s' for transcription", name_.toUtf8().constData());
	return true;
}

void ObsMic::stop()
{
	if (src_) {
		obs_source_remove_audio_capture_callback(src_, onAudio, this);
		obs_log(LOG_INFO, "[asr] stopped capturing '%s'", name_.toUtf8().constData());
		obs_source_release(src_);
		src_ = nullptr;
	}
	std::lock_guard<std::mutex> lk(mutex_);
	if (rs_)
		audio_resampler_destroy(rs_);
	rs_ = nullptr;
	buf_.clear();
	name_.clear();
}

QByteArray ObsMic::take()
{
	std::lock_guard<std::mutex> lk(mutex_);
	QByteArray out;
	out.swap(buf_);
	return out;
}

void ObsMic::onAudio(void *param, obs_source_t *, const audio_data *audio, bool muted)
{
	auto *self = static_cast<ObsMic *>(param);
	std::lock_guard<std::mutex> lk(self->mutex_);
	if (!self->rs_ || !audio || !audio->frames)
		return;
	uint8_t *out[MAX_AV_PLANES] = {};
	uint32_t outFrames = 0;
	uint64_t tsOffset = 0;
	if (!audio_resampler_resample(self->rs_, out, &outFrames, &tsOffset, (const uint8_t *const *)audio->data,
				      audio->frames) ||
	    !outFrames || !out[0])
		return;
	const int bytes = (int)outFrames * 4;
	if (muted)
		self->buf_.append(QByteArray(bytes, '\0')); // a muted mic is silence, not missing time
	else
		self->buf_.append(reinterpret_cast<const char *>(out[0]), bytes);
	if (self->buf_.size() > kMaxBytes)
		self->buf_.remove(0, self->buf_.size() - kMaxBytes);
}

} // namespace teb
