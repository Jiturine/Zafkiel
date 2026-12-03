namespace Zafkiel
{
    // 数值与原生 KeyCode 一致，字母键使用小写键码，与键盘大小写状态无关。
    public enum KeyCode : uint
    {
        Space = 0x20, Escape = 0x1b, Return = 0x0d, Tab = 0x09,
        A = 0x61, B, C, D, E, F, G, H, I, J, K, L, M,
        N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
        Num0 = 0x30, Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9,
        Right = 0x4000004f, Left = 0x40000050, Down = 0x40000051, Up = 0x40000052,
        LCtrl = 0x400000e0, LShift = 0x400000e1, LAlt = 0x400000e2,
        RCtrl = 0x400000e4, RShift = 0x400000e5, RAlt = 0x400000e6
    }

    public enum MouseButton : uint { Left = 1, Middle = 2, Right = 3 }

    public static class Input
    {
        public static bool IsKeyDown(KeyCode key) => InternalCalls.Input_IsKeyDown((uint)key);
        public static bool IsKeyPressed(KeyCode key) => InternalCalls.Input_IsKeyPressed((uint)key);
        public static bool IsKeyReleased(KeyCode key) => InternalCalls.Input_IsKeyReleased((uint)key);
        public static bool IsMouseButtonDown(MouseButton button) => InternalCalls.Input_IsMouseButtonDown((uint)button);
        public static bool IsMouseButtonPressed(MouseButton button) => InternalCalls.Input_IsMouseButtonPressed((uint)button);
        public static bool IsMouseButtonReleased(MouseButton button) => InternalCalls.Input_IsMouseButtonReleased((uint)button);
    }
}
