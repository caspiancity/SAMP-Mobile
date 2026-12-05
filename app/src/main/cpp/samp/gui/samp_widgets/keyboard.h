#pragma once

#include <list>
#include <jni.h>

class KeyboardInput : public Widget
{
public:
        KeyboardInput();

        virtual void performLayout() override;
        virtual void touchEvent(const ImVec2& pos, TouchType type) override;

        void clear() { m_input.clear(); m_caption.clear(); m_caret = 0; }

        void addCharToInput(char value);
        void addStringToInput(const std::string& value);
        void popCharFromInput();

        void setInputString(const std::string& string) { m_input = string; m_caption = string; m_caret = (int)m_input.size(); } // KBFIX_V3 + KBIOS_V5
        const std::string& inputString() const { return m_input; }

        virtual void draw(ImGuiRenderer* rendderer) override;

private:
        Button* m_buttonNext;
        Button* m_buttonPrev;
        Button* m_buttonTub;
        std::string m_caption;
        std::string m_input;
        int m_caret = 0;
};

class KeyboardLayout : public Layout
{
protected:
        enum class ExtendedKey
        {
                NONE,
                SHIFT_ON,
                SHIFT_OFF,
                BACKSPACE,
                NUM,
                LANG_AZE,
                LANG_ENG,
                SPACE,
                SEND,
                EMOJI,
                EMOJI_PREV,
                EMOJI_NEXT
        };

public:
        enum class Type
        {
                ENG_LOWER,
                ENG_UPPER,
                AZE_LOWER,
                AZE_UPPER,
                NUM,
                EMOJI
        };

        enum class KeyCase
        {
                UPPER,
                LOWER
        };

        class Row : public Layout
        {
        public:
                Row();

                class Key : public Button
                {
                public:
                        Key(const std::string& caption, char value);
                        Key(const std::string& caption, const std::string& valueStr);
                        Key(ExtendedKey extended_key);

                        virtual void draw(ImGuiRenderer* renderer) override;
                        virtual void touchPopEvent() override;

                        char value() const { return m_value; }
                        const std::string& valueStr() const { return m_valueStr; }
                        void setValueString(const std::string& caption, const std::string& value) { setCaption(caption); m_valueStr = value; m_isStringValue = true; }

                private:
                        ExtendedKey m_extendedKey;
                        char m_value;
                        std::string m_valueStr;
                        bool m_isStringValue;
                };

                KeyboardLayout::Row::Key* addKey(const std::string& caption, char value);
                KeyboardLayout::Row::Key* addKey(const std::string& caption, const std::string& valueStr);
                KeyboardLayout::Row::Key* addKey(ExtendedKey extended_key);
        };

        KeyboardLayout();

        virtual void performLayout() override;

protected:
        Row* m_rows[5];
};

class KeyboardLayoutLowerENG : public KeyboardLayout
{
public:
        KeyboardLayoutLowerENG();
        virtual void performLayout() override;
};

class KeyboardLayoutUpperENG : public KeyboardLayout
{
public:
        KeyboardLayoutUpperENG();
        virtual void performLayout() override;
};

class KeyboardLayoutLowerAZE : public KeyboardLayout
{
public:
        KeyboardLayoutLowerAZE();
        virtual void performLayout() override;
};

class KeyboardLayoutUpperAZE : public KeyboardLayout
{
public:
        KeyboardLayoutUpperAZE();
        virtual void performLayout() override;
};

class KeyboardLayoutNUM : public KeyboardLayout
{
public:
        KeyboardLayoutNUM();
        virtual void performLayout() override;
};

class KeyboardLayoutEMOJI : public KeyboardLayout
{
public:
        KeyboardLayoutEMOJI();
        virtual void performLayout() override;
        void setPage(int page);
        int page() const { return m_page; }
private:
        int m_page = 0;
        bool m_built = false;
        Row::Key* m_emojiKeys[18] = {};
};

#define KEYBOARD_MAX_HISTORY_MESSAGES        10

class KeyboardHistory
{
public:
        KeyboardHistory();
        void add(const std::string& message);

        void reset();
        const std::string next();
        const std::string prev();

private:
        std::vector<std::string> m_vMessages;
        int m_index;
        int m_count;
};

class Keyboard : public Widget
{
public:
        Keyboard();

        void show(Widget* caller);
        void hide();
        void send();
        void sendForGB(JNIEnv *pEnv, jobject thiz, jbyteArray str);

        virtual void performLayout() override;
        virtual void draw(ImGuiRenderer* renderer) override;
        KeyboardInput* input() const { return m_input; }
        KeyboardHistory* history() const { return m_history; }
        void setActiveLayout(KeyboardLayout::Type type);
        void changeCase(KeyboardLayout::KeyCase key_case);
        void changeEmojiPage(int direction);

        void activateEvent(bool active) override;

private:
        KeyboardLayout* m_activeLayout;
        KeyboardLayout::Type m_activeLayoutType;

        KeyboardInput* m_input;
        KeyboardLayoutLowerENG* m_layoutLowerENG;
        KeyboardLayoutUpperENG* m_layoutUpperENG;
        KeyboardLayoutLowerAZE* m_layoutLowerAZE;
        KeyboardLayoutUpperAZE* m_layoutUpperAZE;
        KeyboardLayoutNUM* m_layoutNUM;
        KeyboardLayoutEMOJI* m_layoutEMOJI;
        Widget* m_caller;

        KeyboardHistory* m_history;
};
