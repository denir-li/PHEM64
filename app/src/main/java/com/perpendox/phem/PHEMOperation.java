package com.perpendox.phem;

import android.os.AsyncTask;

/* A potentially longer-running operation that shouldn't be allowed to block
 * the UI thread. E.g. InstallFileOperation, LoadSessionOperation,
 * NewSessionOperation. */
// 可能較耗時、不應阻塞 UI 執行緒的操作，例如 InstallFileOperation、LoadSessionOperation、
// NewSessionOperation。
public abstract class PHEMOperation extends AsyncTask<Void, Void, Boolean> {
    // The fragment that shows the progress dialog. It must be told when the operation ends.
    // 顯示進度對話框的 Fragment；操作結束時必須通知它。
    abstract void Set_Fragment(OperationFragment frag);
    // Texts of the progress dialog
    // 進度對話框的文字
    abstract String Get_Title();
    abstract String Get_Message();
}
