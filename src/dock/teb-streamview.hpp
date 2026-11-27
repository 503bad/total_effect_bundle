/*
 * Total Effect Bundle - StreamView Editor server (sidecar) + small API client.
 *
 * The StreamView editor / overlay pages are served by the StreamView core
 * (Node). If a StreamView Editor app is already running on 127.0.0.1:17420 it
 * is reused; otherwise the bundled node.exe runs data/streamview/app/scripts/
 * serve-obs.js. The child is put in a kill-on-close job object so it never
 * outlives OBS.
 */
#pragma once

#include <QObject>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QUrl>
#include <functional>

class QProcess;
class QNetworkAccessManager;

namespace teb {

class StreamView : public QObject {
	Q_OBJECT
public:
	enum class State { Stopped, Starting, Ready, External, Failed };

	static StreamView &instance();

	void start();
	void stop();
	void restart();

	State state() const { return state_; }
	bool ready() const { return state_ == State::Ready || state_ == State::External; }
	int port() const { return port_; }
	QString errorText() const { return error_; }
	QString stateText() const;

	QString baseUrl() const;
	QString editorUrl() const;
	QString overlayUrl(const QString &layoutId, const QString &part = QString()) const;
	QString partUrl(const QString &pid, const QString &type) const;

	void openEditor(const QString &layoutId = QString());
	void fetchLayouts(std::function<void(const QJsonArray &)> done);
	/* the layout open in the editor (settings.activeLayout) with its name / canvas:
	 * {id, name, canvas:{w,h}}; empty object when unknown */
	void fetchActiveLayout(std::function<void(const QJsonObject &)> done);

signals:
	void stateChanged();

private:
	StreamView();
	void setState(State s, const QString &err = QString());
	void probeThenSpawn();
	void spawn();
	void onStdout();
	void reloadBrowserSources();

	QNetworkAccessManager *net_ = nullptr;
	QProcess *proc_ = nullptr;
	void *job_ = nullptr;
	State state_ = State::Stopped;
	int port_ = 17420;
	QString error_;
	QByteArray outBuf_;
	bool stopping_ = false;
};

} // namespace teb
