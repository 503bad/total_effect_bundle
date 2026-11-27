#include "teb-streamview.hpp"

#include <obs-module.h>
#include <util/bmem.h>

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTimer>
#include <QUrlQuery>

#include "plugin-support.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace teb {

static constexpr int kDefaultPort = 17420;

StreamView &StreamView::instance()
{
	static StreamView *sv = new StreamView(); // lives until process exit
	return *sv;
}

StreamView::StreamView() : QObject(nullptr)
{
	net_ = new QNetworkAccessManager(this);
}

QString StreamView::stateText() const
{
	switch (state_) {
	case State::Stopped:
		return obs_module_text("SV.State.Stopped");
	case State::Starting:
		return obs_module_text("SV.State.Starting");
	case State::Ready:
		return obs_module_text("SV.State.Ready");
	case State::External:
		return obs_module_text("SV.State.External");
	case State::Failed:
		return obs_module_text("SV.State.Failed");
	}
	return QString();
}

void StreamView::setState(State s, const QString &err)
{
	state_ = s;
	error_ = err;
	emit stateChanged();
}

QString StreamView::baseUrl() const
{
	return QStringLiteral("http://127.0.0.1:%1").arg(port_);
}

QString StreamView::editorUrl() const
{
	return baseUrl() + "/editor.html";
}

QString StreamView::overlayUrl(const QString &layoutId, const QString &part) const
{
	QUrl u(baseUrl() + "/overlay");
	QUrlQuery q;
	q.addQueryItem("layout", layoutId);
	if (!part.isEmpty())
		q.addQueryItem("part", part);
	u.setQuery(q);
	return u.toString(QUrl::FullyEncoded);
}

QString StreamView::partUrl(const QString &pid, const QString &type) const
{
	QUrl u(baseUrl() + "/part.html");
	QUrlQuery q;
	q.addQueryItem("pid", pid);
	q.addQueryItem("type", type);
	u.setQuery(q);
	return u.toString(QUrl::FullyEncoded);
}

/* ------------------------------------------------------------ lifecycle */

void StreamView::start()
{
	if (state_ == State::Starting || ready())
		return;
	stopping_ = false;
	port_ = kDefaultPort;
	setState(State::Starting);
	probeThenSpawn();
}

void StreamView::restart()
{
	stop();
	QTimer::singleShot(300, this, [this] { start(); });
}

void StreamView::probeThenSpawn()
{
	// Reuse a StreamView Editor that is already running (standalone app).
	QNetworkRequest req(QUrl(QStringLiteral("http://127.0.0.1:%1/api/status").arg(kDefaultPort)));
	req.setTransferTimeout(1200);
	QNetworkReply *r = net_->get(req);
	connect(r, &QNetworkReply::finished, this, [this, r] {
		r->deleteLater();
		if (stopping_)
			return;
		const QJsonDocument doc = QJsonDocument::fromJson(r->readAll());
		if (r->error() == QNetworkReply::NoError && doc.isObject() && doc.object().contains("app")) {
			port_ = kDefaultPort;
			obs_log(LOG_INFO, "[streamview] using the running StreamView Editor on port %d", port_);
			setState(State::External);
			reloadBrowserSources();
			return;
		}
		spawn();
	});
}

void StreamView::spawn()
{
	char *dir = obs_module_file("streamview");
	// obs_module_file() can be relative to OBS's working directory (bin/64bit);
	// make it absolute before the child gets its own working directory.
	const QString base = dir ? QFileInfo(QString::fromUtf8(dir)).absoluteFilePath() : QString();
	bfree(dir);
	const QString node = QDir(base).filePath("node/node.exe");
	const QString script = QDir(base).filePath("app/scripts/serve-obs.js");
	if (base.isEmpty() || !QFileInfo::exists(node) || !QFileInfo::exists(script)) {
		obs_log(LOG_WARNING, "[streamview] server files missing (%s)", base.toUtf8().constData());
		setState(State::Failed, obs_module_text("SV.Error.Missing"));
		return;
	}

	proc_ = new QProcess(this);
	proc_->setProgram(node);
	proc_->setArguments({script});
	proc_->setWorkingDirectory(QDir(base).filePath("app"));
	QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
	env.insert("PORT", QString::number(kDefaultPort));
	env.insert("NODE_NO_WARNINGS", "1");
	proc_->setProcessEnvironment(env);
	proc_->setProcessChannelMode(QProcess::SeparateChannels);
#ifdef _WIN32
	proc_->setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *a) {
		a->flags |= CREATE_NO_WINDOW;
	});
#endif

	connect(proc_, &QProcess::readyReadStandardOutput, this, &StreamView::onStdout);
	connect(proc_, &QProcess::readyReadStandardError, this, [this] {
		const QByteArray err = proc_->readAllStandardError();
		for (const QByteArray &line : err.split('\n'))
			if (!line.trimmed().isEmpty())
				obs_log(LOG_INFO, "[streamview] %s", line.trimmed().constData());
	});
	connect(proc_, &QProcess::started, this, [this] {
#ifdef _WIN32
		if (!job_) {
			HANDLE job = CreateJobObjectW(nullptr, nullptr);
			if (job) {
				JOBOBJECT_EXTENDED_LIMIT_INFORMATION info = {};
				info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
				SetInformationJobObject(job, JobObjectExtendedLimitInformation, &info, sizeof(info));
				job_ = job;
			}
		}
		if (job_) {
			HANDLE h = OpenProcess(PROCESS_SET_QUOTA | PROCESS_TERMINATE, FALSE,
					       (DWORD)proc_->processId());
			if (h) {
				AssignProcessToJobObject((HANDLE)job_, h);
				CloseHandle(h);
			}
		}
#endif
		obs_log(LOG_INFO, "[streamview] server process started (pid %lld)", (long long)proc_->processId());
	});
	connect(proc_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
		if (stopping_)
			return;
		obs_log(LOG_WARNING, "[streamview] process error %d", (int)e);
		setState(State::Failed, obs_module_text("SV.Error.Start"));
	});
	connect(proc_, &QProcess::finished, this, [this](int code, QProcess::ExitStatus) {
		if (stopping_)
			return;
		obs_log(LOG_WARNING, "[streamview] server exited (code %d)", code);
		setState(State::Failed, obs_module_text("SV.Error.Exited"));
	});

	outBuf_.clear();
	proc_->start();
}

void StreamView::onStdout()
{
	outBuf_ += proc_->readAllStandardOutput();
	int nl;
	while ((nl = outBuf_.indexOf('\n')) >= 0) {
		const QByteArray line = outBuf_.left(nl).trimmed();
		outBuf_.remove(0, nl + 1);
		if (line.startsWith("TEB_READY ")) {
			bool ok = false;
			const int p = line.mid(10).toInt(&ok);
			if (ok && p > 0) {
				port_ = p;
				obs_log(LOG_INFO, "[streamview] server ready on http://127.0.0.1:%d/", port_);
				setState(State::Ready);
				reloadBrowserSources();
			}
		} else if (!line.isEmpty()) {
			obs_log(LOG_INFO, "[streamview] %s", line.constData());
		}
	}
}

void StreamView::stop()
{
	stopping_ = true;
	if (proc_) {
		proc_->disconnect(this);
		if (proc_->state() != QProcess::NotRunning) {
			proc_->closeWriteChannel(); // serve-obs.js exits when stdin closes
			if (!proc_->waitForFinished(1500)) {
				proc_->kill();
				proc_->waitForFinished(1000);
			}
		}
		proc_->deleteLater();
		proc_ = nullptr;
	}
	if (state_ != State::Stopped)
		setState(State::Stopped);
}

/* Browser sources pointing at the server that loaded before it was up show
 * Chromium's error page and never retry: refresh them once it is ready. */
void StreamView::reloadBrowserSources()
{
	struct Ctx {
		QByteArray a, b;
		int n = 0;
	} ctx;
	ctx.a = QStringLiteral("http://127.0.0.1:%1/").arg(port_).toUtf8();
	ctx.b = QStringLiteral("http://localhost:%1/").arg(port_).toUtf8();
	obs_enum_sources(
		[](void *param, obs_source_t *src) {
			auto *c = static_cast<Ctx *>(param);
			if (strcmp(obs_source_get_unversioned_id(src), "browser_source") != 0)
				return true;
			obs_data_t *s = obs_source_get_settings(src);
			const char *url = obs_data_get_string(s, "url");
			const bool ours = url && (strncmp(url, c->a.constData(), c->a.size()) == 0 ||
						  strncmp(url, c->b.constData(), c->b.size()) == 0);
			obs_data_release(s);
			if (!ours)
				return true;
			obs_properties_t *props = obs_source_properties(src);
			obs_property_t *btn = obs_properties_get(props, "refreshnocache");
			if (btn) {
				obs_property_button_clicked(btn, src);
				c->n++;
			}
			obs_properties_destroy(props);
			return true;
		},
		&ctx);
	if (ctx.n)
		obs_log(LOG_INFO, "[streamview] reloaded %d browser source(s)", ctx.n);
}

/* ------------------------------------------------------------------ API */

void StreamView::openEditor(const QString &layoutId)
{
	if (!ready())
		return;
	if (layoutId.isEmpty()) {
		QDesktopServices::openUrl(QUrl(editorUrl()));
		return;
	}
	// The editor opens settings.activeLayout, so select the layout first.
	QNetworkRequest req(QUrl(baseUrl() + "/api/settings"));
	req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
	QJsonObject body;
	body["activeLayout"] = layoutId;
	QNetworkReply *r = net_->put(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
	connect(r, &QNetworkReply::finished, this, [this, r] {
		r->deleteLater();
		QDesktopServices::openUrl(QUrl(editorUrl()));
	});
}

void StreamView::fetchLayouts(std::function<void(const QJsonArray &)> done)
{
	if (!ready()) {
		done(QJsonArray());
		return;
	}
	QNetworkRequest req(QUrl(baseUrl() + "/api/layouts"));
	req.setTransferTimeout(3000);
	QNetworkReply *r = net_->get(req);
	connect(r, &QNetworkReply::finished, this, [r, done] {
		r->deleteLater();
		const QJsonDocument doc = QJsonDocument::fromJson(r->readAll());
		done(doc.isArray() ? doc.array() : QJsonArray());
	});
}

void StreamView::fetchActiveLayout(std::function<void(const QJsonObject &)> done)
{
	if (!ready()) {
		done(QJsonObject());
		return;
	}
	QNetworkRequest req(QUrl(baseUrl() + "/api/status"));
	req.setTransferTimeout(3000);
	QNetworkReply *r = net_->get(req);
	connect(r, &QNetworkReply::finished, this, [this, r, done] {
		r->deleteLater();
		const QJsonObject st = QJsonDocument::fromJson(r->readAll()).object();
		const QString id = st.value("settings").toObject().value("activeLayout").toString();
		if (id.isEmpty()) {
			done(QJsonObject());
			return;
		}
		fetchLayouts([id, done](const QJsonArray &arr) {
			for (const QJsonValue &v : arr)
				if (v.toObject().value("id").toString() == id) {
					done(v.toObject());
					return;
				}
			QJsonObject o;
			o["id"] = id;
			o["name"] = id;
			done(o);
		});
	});
}

} // namespace teb
