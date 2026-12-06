#include "jniutil.h"
#include "game/game.h"
extern CGame *pGame;

static jmethodID ResolveActivityMethod(JNIEnv* env, jobject activity, const char* name, const char* signature)
{
    if (!env || !activity) return nullptr;
    jclass cls = env->GetObjectClass(activity);
    if (!cls || env->ExceptionCheck()) {
        if (env->ExceptionCheck()) env->ExceptionClear();
        return nullptr;
    }
    jmethodID method = env->GetMethodID(cls, name, signature);
    if (env->ExceptionCheck()) {
        env->ExceptionClear();
        method = nullptr;
    }
    env->DeleteLocalRef(cls);
    return method;
}

CJavaWrapper::CJavaWrapper(JNIEnv *env, jobject activity)
{
    this->activity = nullptr;
    m_ready = false;
    s_setPauseState = s_showLoadingScreen = s_hideLoadingScreen = nullptr;
    s_ShowDialog = s_showTab = s_setTab = s_clearTab = s_hideTab = nullptr;
    s_showInputLayout = s_hideInputLayout = s_exitGame = nullptr;
    s_showEditObject = s_hideEditObject = s_ytCommand = s_pickFile = nullptr;
    if (!env || !activity) {
        LOGE("CJavaWrapper: invalid JNI environment/activity");
        return;
    }

    this->activity = env->NewGlobalRef(activity);
    if (!this->activity || env->ExceptionCheck()) {
        if (env->ExceptionCheck()) env->ExceptionClear();
        this->activity = nullptr;
        LOGE("CJavaWrapper: NewGlobalRef failed");
        return;
    }

    // Resolve Java callbacks lazily. Resolving every private Activity method
    // during initializeSAMP made JNI bootstrap fragile on Android 15/R8 builds.
    // A missing optional callback must not abort native startup.
    m_ready = true;
    LOGI("CJavaWrapper: activity reference ready; callbacks will resolve on demand");
}

void CJavaWrapper::ShowKeyboard()
{
    JNIEnv* p;
    javaVM->GetEnv((void**)&p, JNI_VERSION_1_6);
    if (!s_showInputLayout) s_showInputLayout = ResolveActivityMethod(p, activity, "showKeyboard", "()V");
    if (!s_showInputLayout) return;
    p->CallVoidMethod(activity, s_showInputLayout);
    EXCEPTION_CHECK(p);
}

void CJavaWrapper::HideKeyboard()
{
    JNIEnv* p;
    javaVM->GetEnv((void**)&p, JNI_VERSION_1_6);
    if (!s_hideInputLayout) s_hideInputLayout = ResolveActivityMethod(p, activity, "hideKeyboard", "()V");
    if (!s_hideInputLayout) return;
    p->CallVoidMethod(activity, s_hideInputLayout);
    EXCEPTION_CHECK(p);
}

void CJavaWrapper::ShowLoadingScreen()
{
    JNIEnv* p;
    javaVM->GetEnv((void**)&p, JNI_VERSION_1_6);
    if (!s_showLoadingScreen) s_showLoadingScreen = ResolveActivityMethod(p, activity, "showLoadingScreen", "()V");
    if (!s_showLoadingScreen) return;
    p->CallVoidMethod(activity, s_showLoadingScreen);
    EXCEPTION_CHECK(p);
}

void CJavaWrapper::HideLoadingScreen()
{
    JNIEnv* p;
    javaVM->GetEnv((void**)&p, JNI_VERSION_1_6);
    if (!s_hideLoadingScreen) s_hideLoadingScreen = ResolveActivityMethod(p, activity, "hideLoadingScreen", "()V");
    if (!s_hideLoadingScreen) return;
    p->CallVoidMethod(activity, s_hideLoadingScreen);
    EXCEPTION_CHECK(p);
}

void CJavaWrapper::SetPauseState(bool pause)
{
    JNIEnv* p;
    javaVM->GetEnv((void**)&p, JNI_VERSION_1_6);
    if (!s_setPauseState) s_setPauseState = ResolveActivityMethod(p, activity, "setPauseState", "(Z)V");
    if (!s_setPauseState) return;
    p->CallVoidMethod(activity, s_setPauseState, pause);
    EXCEPTION_CHECK(p);
}

void CJavaWrapper::SetTab(int id, char* names, int score, int pings)
{
    JNIEnv* global_env;
    javaVM->GetEnv((void**)&global_env, JNI_VERSION_1_6);

	if (!global_env)
	{
		LOGI("No env");
		return;
	}

	jclass strClass = global_env->FindClass("java/lang/String"); 
	jmethodID ctorID = global_env->GetMethodID(strClass, "<init>", "([BLjava/lang/String;)V"); 
	jstring encoding = global_env->NewStringUTF("UTF-8"); 

	jbyteArray bytes = global_env->NewByteArray(strlen(names)); 
	global_env->SetByteArrayRegion(bytes, 0, strlen(names), (jbyte*)names); 
	jstring str1 = (jstring)global_env->NewObject(strClass, ctorID, bytes, encoding);

    if (!s_setTab) s_setTab = ResolveActivityMethod(global_env, activity, "setTab", "(ILjava/lang/String;II)V");
    if (!s_setTab) return;
    global_env->CallVoidMethod(activity, s_setTab, id, str1, score, pings);

    EXCEPTION_CHECK(global_env);
}

void CJavaWrapper::ShowTab()
{
    JNIEnv* p;
    javaVM->GetEnv((void**)&p, JNI_VERSION_1_6);
    if (!s_showTab) s_showTab = ResolveActivityMethod(p, activity, "showTab", "()V");
    if (!s_showTab) return;
    p->CallVoidMethod(activity, s_showTab);
    EXCEPTION_CHECK(p);
}

void CJavaWrapper::HideTab()
{
    JNIEnv* p;
    javaVM->GetEnv((void**)&p, JNI_VERSION_1_6);
    if (!s_hideTab) s_hideTab = ResolveActivityMethod(p, activity, "hideTab", "()V");
    if (!s_hideTab) return;
    p->CallVoidMethod(activity, s_hideTab);
    EXCEPTION_CHECK(p);
}

void CJavaWrapper::ClearTab()
{
    JNIEnv* p;
    javaVM->GetEnv((void**)&p, JNI_VERSION_1_6);
    if (!s_clearTab) s_clearTab = ResolveActivityMethod(p, activity, "clearTab", "()V");
    if (!s_clearTab) return;
    p->CallVoidMethod(activity, s_clearTab);
    EXCEPTION_CHECK(p);
}

void CJavaWrapper::ShowDialog(int dialogStyle, int dialogID, char* title, char* text, char* button1, char* button2)
{
	JNIEnv* env;
    javaVM->GetEnv((void**)&env, JNI_VERSION_1_6);

	if (!env)
	{
		FLog("No env");
		return;
	}

	std::string sTitle(title);
	std::string sText(text);
	std::string sButton1(button1);
	std::string sButton2(button2);

	jbyteArray jstrTitle = as_byte_array((unsigned char*)sTitle.c_str(), sTitle.length());
	jbyteArray jstrText = as_byte_array((unsigned char*)sText.c_str(), sText.length());
	jbyteArray jstrButton1 = as_byte_array((unsigned char*)sButton1.c_str(), sButton1.length());
	jbyteArray jstrButton2 = as_byte_array((unsigned char*)sButton2.c_str(), sButton2.length());

	env->CallVoidMethod(activity, s_ShowDialog, dialogID, dialogStyle, jstrTitle, jstrText, jstrButton1, jstrButton2);

	EXCEPTION_CHECK(env);
}

void CJavaWrapper::exitGame() {

    JNIEnv* env;
    javaVM->GetEnv((void**)&env, JNI_VERSION_1_6);

    if (!env)
    {
        FLog("No env");
        return;
    }

    if (!s_exitGame) s_exitGame = ResolveActivityMethod(env, this->activity, "exitGame", "()V");
    if (!s_exitGame) return;
    env->CallVoidMethod(this->activity, this->s_exitGame);
}

void CJavaWrapper::ShowEditObject() {

    JNIEnv* env;
    javaVM->GetEnv((void**)&env, JNI_VERSION_1_6);

    if (!env)
    {
        FLog("No env");
        return;
    }

    if (!s_showEditObject) s_showEditObject = ResolveActivityMethod(env, this->activity, "showEditObject", "()V");
    if (!s_showEditObject) return;
    env->CallVoidMethod(this->activity, this->s_showEditObject);
}

void CJavaWrapper::HideEditObject() {

    JNIEnv* env;
    javaVM->GetEnv((void**)&env, JNI_VERSION_1_6);

    if (!env)
    {
        FLog("No env");
        return;
    }

    if (!s_hideEditObject) s_hideEditObject = ResolveActivityMethod(env, this->activity, "hideEditObject", "()V");
    if (!s_hideEditObject) return;
    env->CallVoidMethod(this->activity, this->s_hideEditObject);
}

void CJavaWrapper::YtCommand(const char* arg)
{
    JNIEnv* env;
    javaVM->GetEnv((void**)&env, JNI_VERSION_1_6);

    if (!env) return;
    if (!s_ytCommand) s_ytCommand = ResolveActivityMethod(env, activity, "ytCommand", "([B)V");
    if (!s_ytCommand) return;

    std::string s(arg ? arg : "");
    jbyteArray bytes = as_byte_array((unsigned char*)s.c_str(), s.length());
    env->CallVoidMethod(this->activity, this->s_ytCommand, bytes);
    env->DeleteLocalRef(bytes);
    EXCEPTION_CHECK(env);
}

void CJavaWrapper::PickHandlingFile(int slot, const char* destPath)
{
    JNIEnv* env = nullptr;
    javaVM->GetEnv((void**)&env, JNI_VERSION_1_6);
    if (!env) return;
    if (!s_pickFile) s_pickFile = ResolveActivityMethod(env, activity, "pickHandlingFile", "(ILjava/lang/String;)V");
    if (!s_pickFile) return;

    jstring js = env->NewStringUTF(destPath ? destPath : "");
    env->CallVoidMethod(activity, s_pickFile, slot, js);
    env->DeleteLocalRef(js);
    EXCEPTION_CHECK(env);
}
