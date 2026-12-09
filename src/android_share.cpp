#include "android_share.h"

#include <QtAndroidExtras/QAndroidJniEnvironment>
#include <QtAndroidExtras/QAndroidJniObject>
#include <QtAndroidExtras/QtAndroid>
#include <QtCore/QString>

#include <algorithm>

namespace {

constexpr jint kFlagGrantReadUriPermission = 0x00000001;
constexpr const char* kRelativePath = "Download/logshare/";

QAndroidJniObject JString(const std::string& text) {
    return QAndroidJniObject::fromString(QString::fromUtf8(text.data(), static_cast<int>(text.size())));
}

// Clears a pending Java exception; true if there was one.
bool Threw(QAndroidJniEnvironment& env) {
    if (!env->ExceptionCheck()) {
        return false;
    }
    env->ExceptionDescribe();
    env->ExceptionClear();
    return true;
}

// Copies bytes into Download/logshare/<name>; returns its content:// URI.
QAndroidJniObject WriteToDownloads(const std::string& bytes, const std::string& name, std::string* error) {
    QAndroidJniEnvironment env;
    const jint sdk = QAndroidJniObject::getStaticField<jint>("android/os/Build$VERSION", "SDK_INT");
    if (Threw(env) || sdk < 29) {
        *error = "MediaStore Downloads needs Android 10 (API 29), have " + std::to_string(sdk);
        return QAndroidJniObject();
    }
    QAndroidJniObject activity = QtAndroid::androidActivity();
    if (!activity.isValid()) {
        *error = "no Android activity";
        return QAndroidJniObject();
    }
    QAndroidJniObject resolver =
        activity.callObjectMethod("getContentResolver", "()Landroid/content/ContentResolver;");
    QAndroidJniObject collection = QAndroidJniObject::getStaticObjectField(
        "android/provider/MediaStore$Downloads", "EXTERNAL_CONTENT_URI", "Landroid/net/Uri;");
    if (Threw(env) || !resolver.isValid() || !collection.isValid()) {
        *error = "no content resolver or Downloads collection";
        return QAndroidJniObject();
    }

    // Replace our earlier copy. After a reinstall the old row is no longer
    // ours and the delete fails; MediaStore then names the new one "(1)".
    jclass string_class = env->FindClass("java/lang/String");
    jobjectArray args = env->NewObjectArray(2, string_class, nullptr);
    QAndroidJniObject display_name = JString(name);
    QAndroidJniObject relative_path = JString(kRelativePath);
    env->SetObjectArrayElement(args, 0, display_name.object<jstring>());
    env->SetObjectArrayElement(args, 1, relative_path.object<jstring>());
    resolver.callMethod<jint>("delete", "(Landroid/net/Uri;Ljava/lang/String;[Ljava/lang/String;)I",
                              collection.object(), JString("_display_name=? AND relative_path=?").object<jstring>(),
                              args);
    Threw(env);
    env->DeleteLocalRef(args);
    env->DeleteLocalRef(string_class);

    QAndroidJniObject values("android/content/ContentValues");
    const std::pair<const char*, std::string> fields[] = {
        {"_display_name", name}, {"mime_type", "text/plain"}, {"relative_path", kRelativePath}};
    for (const auto& field : fields) {
        values.callMethod<void>("put", "(Ljava/lang/String;Ljava/lang/String;)V", JString(field.first).object<jstring>(),
                                JString(field.second).object<jstring>());
    }
    QAndroidJniObject uri = resolver.callObjectMethod(
        "insert", "(Landroid/net/Uri;Landroid/content/ContentValues;)Landroid/net/Uri;", collection.object(),
        values.object());
    if (Threw(env) || !uri.isValid()) {
        *error = "MediaStore insert failed";
        return QAndroidJniObject();
    }
    QAndroidJniObject stream = resolver.callObjectMethod(
        "openOutputStream", "(Landroid/net/Uri;Ljava/lang/String;)Ljava/io/OutputStream;", uri.object(),
        JString("wt").object<jstring>());
    if (Threw(env) || !stream.isValid()) {
        *error = "cannot open the Downloads copy";
        return QAndroidJniObject();
    }
    constexpr std::size_t kChunk = 64 * 1024;
    bool failed = false;
    for (std::size_t offset = 0; offset < bytes.size() && !failed; offset += kChunk) {
        const jsize count = static_cast<jsize>(std::min(kChunk, bytes.size() - offset));
        jbyteArray chunk = env->NewByteArray(count);
        env->SetByteArrayRegion(chunk, 0, count, reinterpret_cast<const jbyte*>(bytes.data() + offset));
        stream.callMethod<void>("write", "([BII)V", chunk, 0, count);
        failed = Threw(env);
        env->DeleteLocalRef(chunk);
    }
    stream.callMethod<void>("close", "()V");
    if (Threw(env) || failed) {
        *error = "writing the Downloads copy failed (storage full?)";
        return QAndroidJniObject();
    }
    return uri;
}

bool StartShare(const QAndroidJniObject& uri, const std::string& subject, const std::string& text,
                std::string* error) {
    QAndroidJniEnvironment env;
    QAndroidJniObject activity = QtAndroid::androidActivity();
    QAndroidJniObject intent("android/content/Intent", "(Ljava/lang/String;)V",
                             JString("android.intent.action.SEND").object<jstring>());
    intent.callObjectMethod("setType", "(Ljava/lang/String;)Landroid/content/Intent;",
                            JString("text/plain").object<jstring>());
    intent.callObjectMethod("putExtra", "(Ljava/lang/String;Ljava/lang/String;)Landroid/content/Intent;",
                            JString("android.intent.extra.SUBJECT").object<jstring>(),
                            JString(subject).object<jstring>());
    if (uri.isValid()) {
        intent.callObjectMethod("putExtra", "(Ljava/lang/String;Landroid/os/Parcelable;)Landroid/content/Intent;",
                                JString("android.intent.extra.STREAM").object<jstring>(), uri.object());
        // The grant travels with ClipData through the chooser.
        QAndroidJniObject clip = QAndroidJniObject::callStaticObjectMethod(
            "android/content/ClipData", "newRawUri",
            "(Ljava/lang/CharSequence;Landroid/net/Uri;)Landroid/content/ClipData;", JString(subject).object(),
            uri.object());
        intent.callMethod<void>("setClipData", "(Landroid/content/ClipData;)V", clip.object());
        intent.callObjectMethod("addFlags", "(I)Landroid/content/Intent;", kFlagGrantReadUriPermission);
    } else {
        intent.callObjectMethod("putExtra", "(Ljava/lang/String;Ljava/lang/String;)Landroid/content/Intent;",
                                JString("android.intent.extra.TEXT").object<jstring>(), JString(text).object<jstring>());
    }
    QAndroidJniObject chooser = QAndroidJniObject::callStaticObjectMethod(
        "android/content/Intent", "createChooser",
        "(Landroid/content/Intent;Ljava/lang/CharSequence;)Landroid/content/Intent;", intent.object(),
        JString(subject).object());
    if (Threw(env) || !chooser.isValid() || !activity.isValid()) {
        *error = "cannot build the share intent";
        return false;
    }
    activity.callMethod<void>("startActivity", "(Landroid/content/Intent;)V", chooser.object());
    if (Threw(env)) {
        *error = "startActivity failed";
        return false;
    }
    return true;
}

}  // namespace

ShareOutcome ShareLogAndroid(const std::string& bytes, const std::string& file_name, const std::string& subject,
                             const std::string& fallback_text) {
    ShareOutcome outcome;
    std::string why;
    QAndroidJniObject uri = WriteToDownloads(bytes, file_name, &why);
    if (uri.isValid() && StartShare(uri, subject, std::string(), &why)) {
        outcome.ok = true;
        outcome.route = "mediastore";
        return outcome;
    }
    outcome.error = why;
    std::string text_error;
    if (StartShare(QAndroidJniObject(), subject, fallback_text, &text_error)) {
        outcome.ok = true;
        outcome.route = "text";
        return outcome;
    }
    outcome.error += "; " + text_error;
    return outcome;
}
