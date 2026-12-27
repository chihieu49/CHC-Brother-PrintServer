package com.chc.printer;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.DashPathEffect;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;
import android.util.AttributeSet;
import android.view.MotionEvent;
import android.view.View;

public class CropZoomImageView extends View {
    public interface OnSelectionListener {
        void onSelectionChanged(boolean hasSelection);
    }

    private Bitmap bitmap;
    private float zoom = 0f; // 0 = Fit
    private float panX = 0f, panY = 0f;
    private float dispScale = 1f, drawLeft = 0f, drawTop = 0f, drawW = 0f, drawH = 0f;

    private float startX, startY;
    private boolean dragging = false;
    private RectF selViewRect = null;
    private OnSelectionListener selectionListener;

    private final Paint bmpPaint = new Paint(Paint.FILTER_BITMAP_FLAG);
    private final Paint fillPaint = new Paint();
    private final Paint strokePaint = new Paint();

    public CropZoomImageView(Context ctx) { super(ctx); init(); }
    public CropZoomImageView(Context ctx, AttributeSet attrs) { super(ctx, attrs); init(); }
    public CropZoomImageView(Context ctx, AttributeSet attrs, int def) { super(ctx, attrs, def); init(); }

    private void init() {
        fillPaint.setColor(0x2E38BDF8);
        fillPaint.setStyle(Paint.Style.FILL);
        strokePaint.setColor(0xFF38BDF8);
        strokePaint.setStyle(Paint.Style.STROKE);
        strokePaint.setStrokeWidth(4f);
        strokePaint.setPathEffect(new DashPathEffect(new float[]{14f, 10f}, 0f));
    }

    public void setOnSelectionListener(OnSelectionListener l) { this.selectionListener = l; }

    public void setImageBitmap(Bitmap bmp) {
        this.bitmap = bmp;
        clearSelection();
        invalidate();
    }

    public void zoomIn() {
        float base = (zoom <= 0f) ? 1.0f : zoom;
        zoom = Math.min(3.5f, base * 1.25f);
        clearSelection();
        invalidate();
    }

    public void zoomOut() {
        float base = (zoom <= 0f) ? 1.0f : zoom;
        zoom = Math.max(0.4f, base / 1.25f);
        if (Math.abs(zoom - 1.0f) < 0.08f) zoom = 0f;
        clearSelection();
        invalidate();
    }

    public void zoomFit() {
        zoom = 0f;
        panX = 0f;
        panY = 0f;
        clearSelection();
        invalidate();
    }

    public String getZoomLabel() {
        return (zoom <= 0f) ? "Fit" : Math.round(zoom * 100f) + "%";
    }

    public void clearSelection() {
        selViewRect = null;
        dragging = false;
        if (selectionListener != null) selectionListener.onSelectionChanged(false);
        invalidate();
    }

    public Rect getCropRectInBitmap() {
        if (bitmap == null || selViewRect == null || dispScale <= 0f) return null;
        int bw = bitmap.getWidth(), bh = bitmap.getHeight();
        int x0 = Math.max(0, Math.min(bw - 1, Math.round((selViewRect.left - drawLeft) / dispScale)));
        int y0 = Math.max(0, Math.min(bh - 1, Math.round((selViewRect.top - drawTop) / dispScale)));
        int x1 = Math.max(x0 + 1, Math.min(bw, Math.round((selViewRect.right - drawLeft) / dispScale)));
        int y1 = Math.max(y0 + 1, Math.min(bh, Math.round((selViewRect.bottom - drawTop) / dispScale)));
        if ((x1 - x0) < 16 || (y1 - y0) < 16) return null;
        return new Rect(x0, y0, x1, y1);
    }

    @Override
    protected void onDraw(Canvas canvas) {
        super.onDraw(canvas);
        canvas.drawColor(0xFF0B1220);
        if (bitmap == null || bitmap.getWidth() <= 0 || bitmap.getHeight() <= 0) return;

        int vw = getWidth(), vh = getHeight();
        int bw = bitmap.getWidth(), bh = bitmap.getHeight();
        float fitScale = Math.min((vw - 8f) / bw, (vh - 8f) / bh);
        dispScale = (zoom <= 0f) ? fitScale : fitScale * zoom;
        drawW = bw * dispScale;
        drawH = bh * dispScale;
        drawLeft = (vw - drawW) * 0.5f + panX;
        drawTop = (vh - drawH) * 0.5f + panY;

        RectF dst = new RectF(drawLeft, drawTop, drawLeft + drawW, drawTop + drawH);
        canvas.drawBitmap(bitmap, null, dst, bmpPaint);

        if (selViewRect != null) {
            canvas.drawRect(selViewRect, fillPaint);
            canvas.drawRect(selViewRect, strokePaint);
        }
    }

    @Override
    public boolean onTouchEvent(MotionEvent ev) {
        if (bitmap == null) return super.onTouchEvent(ev);
        if (getParent() != null) getParent().requestDisallowInterceptTouchEvent(true);
        float x = Math.max(drawLeft, Math.min(drawLeft + drawW, ev.getX()));
        float y = Math.max(drawTop, Math.min(drawTop + drawH, ev.getY()));
        switch (ev.getActionMasked()) {
            case MotionEvent.ACTION_DOWN:
                startX = x; startY = y;
                dragging = true;
                selViewRect = new RectF(x, y, x, y);
                if (selectionListener != null) selectionListener.onSelectionChanged(false);
                invalidate();
                return true;
            case MotionEvent.ACTION_MOVE:
                if (dragging) {
                    selViewRect = new RectF(Math.min(startX, x), Math.min(startY, y), Math.max(startX, x), Math.max(startY, y));
                    invalidate();
                }
                return true;
            case MotionEvent.ACTION_UP:
            case MotionEvent.ACTION_CANCEL:
                dragging = false;
                boolean ok = (getCropRectInBitmap() != null);
                if (!ok) selViewRect = null;
                if (selectionListener != null) selectionListener.onSelectionChanged(ok);
                invalidate();
                return true;
        }
        return super.onTouchEvent(ev);
    }
}
