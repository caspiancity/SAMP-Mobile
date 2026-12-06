#include "jniutil.h"
#include "game/game.h"
extern CGame *pGame;

CJavaWrapper::CJavaWrapper(JNIEnv *env, jobject activity)
{
    if (!env || !activity) {
        FLog("CJavaWrapper: invalid JNI environment/activity");
        return;
    }

    this->activity = env->NewGlobalRef(activity);
    if (!this->activity || env->ExceptionCheck()) {
        FLog("CJavaWrapper: NewGlobalRef failed");
        if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
        return;
    }

    jclass clas = env->GetObjectClass(activity);
    if (!clas || env->ExceptionCheck()) {
        FLog("CJavaWrapper: GetObjectClass failed");
        if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
        return;
    }

    bool valid = true;
    auto getMethod = [&](const char* name, const char* signature) -> jmethodID {
        FLog("CJavaWrapper: resolving %s %s", name, signature);
        jmethodID method = env->GetMethodID(clas, name, signature);
        if (env->ExceptionCheck()) {
            FLog("CJavaWrapper: exception resolving %s %s", name, signature);
            env->ExceptionDescribe();
            env->ExceptionClear();
            valid = false;
            return nullptr;
        }
        if (!method) {
            FLog("CJavaWrapper: method not found: %s %s", name, signature);
            valid = false;
        } else {
            FLog("CJavaWrapper: resolved %s", name);
        }
        return method;
    };

    s_showTab = getMethod("showTab", "()V");
    s_hideTab = getMethod("hideTab", "()V");
    s_clearTab = getMethod("clearTab", "()V");
    s_setTab = getMethod("setTab", "(ILjava/lang/String;II)V");
    s_showLoadingScreen = getMethod("showLoadingScreen", "()V");
    s_hideLoadingScreen = getMethod("hideLoadingScreen", "()V");
    s_setPauseState = getMethod("setPauseState", "(Z)V");
    s_ShowDialog = getMethod("showDialog", "(II[B[B[B[B)V");
    s_showInputLayout = getMethod("showKeyboard", "()V");
    s_hideInputLayout = getMethod("hideKeyboard", "()V");
    s_exitGame = getMethod("exitGame", "()V");
    s_showEditObject = getMethod("showEditObject", "()V");
    s_hideEditObject = getMethod("hideEditObject", "()V");
    s_ytCommand = getMethod("ytCommand", "([B)V");
    s_pickFile = getMethod("pickHandlingFile", "(ILjava/lang/String;)V");

    env->DeleteLocalRef(clas);
    if (!valid) {
        FLog("CJavaWrapper: bridge rejected because one or more Java methods are missing");
        return;
    }

    m_ready = true;
    FLog("CJavaWrapper: all Java callbacks resolved");
}

void CJavaWrapper::ShowKeyboard()
{
    JNIEnv* p;
    javaVM->GetEnv((void**)&p, JNI_VERSION_1_6);
    p->CallVoidMethod(activity, s_showInputLayout);
    EXCEPTION_CHECK(p);
}

void CJavaWrapper::HideKeyboard()
{
    JNIEnv* p;
    javaVM->GetEnv((void**)&p, JNI_VERSION_1_6);
    p->CallVoidMethod(activity, s_hideInputLayout);
    EXCEPTION_CHECK(p);
}

void CJavaWrapper::ShowLoadingScreen()
{
    JNIEnv* p;
    javaVM->GetEnv((void**)&p, JNI_VERSION_1_6);
    p->CallVoidMethod(activity, s_showLoadingScreen);
    EXCEPTION_CHECK(p);
}

void CJavaWrapper::HideLoadingScreen()
{
    JNIEnv* p;
    javaVM->GetEnv((void**)&p, JNI_VERSION_1_6);
    p->CallVoidMethod(activity, s_hideLoadingScreen);
    EXCEPTION_CHECK(p);
}

void CJavaWrapper::SetPauseState(bool pause)
{
    JNIEnv* p;
    javaVM->GetEnv((void**)&p, JNI_VERSION_1_6);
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

    global_env->CallVoidMethod(activity, s_setTab, id, str1, score, pings);

    EXCEPTION_CHECK(global_env);
}

void CJavaWrapper::ShowTab()
{
    JNIEnv* p;
    javaVM->GetEnv((void**)&p, JNI_VERSION_1_6);
    p->CallVoidMethod(activity, s_showTab);
    EXCEPTION_CHECK(p);
}

void CJavaWrapper::HideTab()
{
    JNIEnv* p;
    javaVM->GetEnv((void**)&p, JNI_VERSION_1_6);
    p->CallVoidMethod(activity, s_hideTab);
    EXCEPTION_CHECK(p);
}

void CJavaWrapper::ClearTab()
{
    JNIEnv* p;
    javaVM->GetEnv((void**)&p, JNI_VERSION_1_6);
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

    env->CallVoidMethod(this->activity, this->s_hideEditObject);
}

void CJavaWrapper::YtCommand(const char* arg)
{
    JNIEnv* env;
    javaVM->GetEnv((void**)&env, JNI_VERSION_1_6);

    if (!env || !s_ytCommand)
    {
        FLog("No env or ytCommand");
        return;
    }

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
    if (!env || !s_pickFile) return;

    jstring js = env->NewStringUTF(destPath ? destPath : "");
    env->CallVoidMethod(activity, s_pickFile, slot, js);
    env->DeleteLocalRef(js);
    EXCEPTION_CHECK(env);
}
