// WHACK-A-MOLE

#include <GL/glut.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <time.h>

// window
int phyWidth  = 700;
int phyHeight = 700;
int logWidth  = 100;
int logHeight = 100;

const float GAME_TIME = 30.0f;     // seconds per round
int   score = 0, best = 0;
float timeLeft = GAME_TIME;
int   started = 0, paused = 0, gameOver = 0;

int   speedLevel = 1;                       // 1..3 (arrow keys)
int   showFrames[3] = {90, 60, 40};         // how long the mole stays
float growSpeed[3]  = {0.06f, 0.09f, 0.13f};

int   moleHole = -1;               // 0..8 (which hole)
float moleScale = 0.0f;            // 0..1 (mole pops up by growing)
int   moleFrames = 0;

// animation variables
float sunAngle = 0;
float cloudX = 20;

// stars (appear at night)
const int NUM_STARS = 30;
float starX[NUM_STARS], starY[NUM_STARS];

// hit effect
int   effectFrames = 0;
float effectX = 0, effectY = 0;

// mouse
float mouseX = 50, mouseY = 50;

// hole centres: 3 columns x 3 rows
float holeX[3] = {20, 50, 80};
float holeY[3] = {15, 33, 51};

#define PI 3.14159265f


void drawLineBresenham(int x1, int y1, int x2, int y2)
{
    int dx = x2 - x1;
    int dy = y2 - y1;
    int p  = 2 * dy - dx;
    int x = x1, y = y1;

    glPointSize(7);
    glBegin(GL_POINTS);
    glVertex2i(x, y);
    while (x < x2)
    {
        x++;
        if (p < 0)
            p = p + 2 * dy;
        else
        {
            y++;
            p = p + 2 * dy - 2 * dx;
        }
        glVertex2i(x, y);
    }
    glEnd();
}


void drawLineDDA(float x1, float y1, float x2, float y2)
{
    float dx = x2 - x1;
    float dy = y2 - y1;
    int steps = (fabs(dx) > fabs(dy)) ? (int)fabs(dx) : (int)fabs(dy);
    float xInc = dx / steps;
    float yInc = dy / steps;
    float x = x1, y = y1;

    glPointSize(7);
    glBegin(GL_POINTS);
    glVertex2i((int)(x + 0.5), (int)(y + 0.5));
    for (int k = 0; k < steps; k++)
    {
        x += xInc;
        y += yInc;
        glVertex2i((int)(x + 0.5), (int)(y + 0.5));
    }
    glEnd();
}


void plot8(int xc, int yc, int x, int y)
{
    glVertex2i(xc + x, yc + y);
    glVertex2i(xc - x, yc + y);
    glVertex2i(xc + x, yc - y);
    glVertex2i(xc - x, yc - y);
    glVertex2i(xc + y, yc + x);
    glVertex2i(xc - y, yc + x);
    glVertex2i(xc + y, yc - x);
    glVertex2i(xc - y, yc - x);
}

void drawCircleMidpoint(int xc, int yc, int r)
{
    int x = 0, y = r;
    int p = 1 - r;

    glBegin(GL_POINTS);
    while (x <= y)
    {
        plot8(xc, yc, x, y);
        x++;
        if (p < 0)
            p = p + 2 * x + 1;
        else
        {
            y--;
            p = p + 2 * x - 2 * y + 1;
        }
    }
    glEnd();
}

// Smooth FILLED circle
void drawFilledMidpoint(float cx, float cy, float r)
{
    glPushMatrix();
        glTranslatef(cx, cy, 0);
        glScalef(0.1f, 0.1f, 1);
        glPointSize(2);
        for (int i = (int)(r * 10); i >= 0; i--)
            drawCircleMidpoint(0, 0, i);
    glPopMatrix();
}


void printSome(const char *str, int x, int y)
{
    glRasterPos2d(x, y);
    for (int i = 0; i < (int)strlen(str); i++)
        glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, str[i]);
}

void printSmall(const char *str, int x, int y)
{
    glRasterPos2d(x, y);
    for (int i = 0; i < (int)strlen(str); i++)
        glutBitmapCharacter(GLUT_BITMAP_HELVETICA_12, str[i]);
}


void drawEllipse(float cx, float cy, float rx, float ry)
{
    glBegin(GL_POLYGON);
    for (int i = 0; i < 24; i++)
    {
        float a = 2 * PI * i / 24;
        glVertex2f(cx + rx * cos(a), cy + ry * sin(a));
    }
    glEnd();
}


void applyMatrix(float m[3][3], float &x, float &y)
{
    float newX = m[0][0] * x + m[0][1] * y + m[0][2] * 1;
    float newY = m[1][0] * x + m[1][1] * y + m[1][2] * 1;
    x = newX;
    y = newY;
}

float molS[3][3];    // scaling matrix
float molT[3][3];    // translation matrix

// local point (mole drawn around 0,0)  ->  scale  ->  translate  ->  screen
void toScreen(float lx, float ly, float &sx, float &sy)
{
    sx = lx;
    sy = ly;
    applyMatrix(molS, sx, sy);
    applyMatrix(molT, sx, sy);
}

void moleVertex(float lx, float ly)
{
    float x, y;
    toScreen(lx, ly, x, y);
    glVertex2f(x, y);
}

// a polygon ellipse in the mole's local coordinates
void moleEllipse(float lx, float ly, float rx, float ry)
{
    glBegin(GL_POLYGON);
    for (int i = 0; i < 24; i++)
    {
        float a = 2 * PI * i / 24;
        moleVertex(lx + rx * cos(a), ly + ry * sin(a));
    }
    glEnd();
}

void drawMole(float hx, float hy, float s)
{
    // build the two matrices
    molS[0][0] = s; molS[0][1] = 0; molS[0][2] = 0;
    molS[1][0] = 0; molS[1][1] = s; molS[1][2] = 0;
    molS[2][0] = 0; molS[2][1] = 0; molS[2][2] = 1;

    molT[0][0] = 1; molT[0][1] = 0; molT[0][2] = hx;
    molT[1][0] = 0; molT[1][1] = 1; molT[1][2] = hy + 4;
    molT[2][0] = 0; molT[2][1] = 0; molT[2][2] = 1;

    glColor3f(0.45f, 0.28f, 0.14f);
    moleEllipse(-4.6f, 4.6f, 1.9f, 1.9f);     // ears
    moleEllipse( 4.6f, 4.6f, 1.9f, 1.9f);
    glColor3f(0.95f, 0.6f, 0.65f);
    moleEllipse(-4.6f, 4.6f, 1.0f, 1.0f);     // inner ears
    moleEllipse( 4.6f, 4.6f, 1.0f, 1.0f);

    glColor3f(0.5f, 0.3f, 0.15f);
    moleEllipse(0, 0, 6.2f, 5.8f);            // head

    glColor3f(0.88f, 0.72f, 0.52f);
    moleEllipse(0, -1.8f, 3.3f, 2.5f);        // snout
    glColor3f(0.3f, 0.12f, 0.15f);
    moleEllipse(0, -0.7f, 1.3f, 0.8f);        // nose

    glColor3f(1, 1, 1);
    glBegin(GL_QUADS);                        // two teeth
        moleVertex(-1.0f, -2.4f); moleVertex(-0.1f, -2.4f);
        moleVertex(-0.1f, -3.8f); moleVertex(-1.0f, -3.8f);
        moleVertex( 0.1f, -2.4f); moleVertex( 1.0f, -2.4f);
        moleVertex( 1.0f, -3.8f); moleVertex( 0.1f, -3.8f);
    glEnd();

    glColor3f(0.2f, 0.1f, 0.05f);
    glBegin(GL_LINES);                        // whiskers
        moleVertex(-2.2f, -1.4f); moleVertex(-5.5f, -0.8f);
        moleVertex(-2.2f, -2.0f); moleVertex(-5.5f, -2.4f);
        moleVertex( 2.2f, -1.4f); moleVertex( 5.5f, -0.8f);
        moleVertex( 2.2f, -2.0f); moleVertex( 5.5f, -2.4f);
    glEnd();

    // eyes
    float ex, ey;
    toScreen(-2.3f, 2.2f, ex, ey);
    glColor3f(1, 1, 1);  drawFilledMidpoint(ex, ey, 1.3f * s);
    glColor3f(0, 0, 0);  drawFilledMidpoint(ex + 0.2f * s, ey - 0.1f * s, 0.6f * s);
    toScreen( 2.3f, 2.2f, ex, ey);
    glColor3f(1, 1, 1);  drawFilledMidpoint(ex, ey, 1.3f * s);
    glColor3f(0, 0, 0);  drawFilledMidpoint(ex - 0.2f * s, ey - 0.1f * s, 0.6f * s);
}


void drawStars(float t)
{
    int shown = (int)((t - 0.4f) * 50);            // more stars as t grows
    if (shown > NUM_STARS) shown = NUM_STARS;
    glColor3f(1, 1, 1);
    for (int i = 0; i < shown; i++)
        drawFilledMidpoint(starX[i], starY[i], 0.4f);   // round star
}

void drawSun(float t)
{
    glPushMatrix();
        glTranslatef(85, 80 - 20 * t, 0);          // sun slowly sets

        glColor3f(1.0f, 0.9f, 0.1f);
        drawFilledMidpoint(0, 0, 4.3f);             // round sun disc (midpoint circle)

        glPushMatrix();
            glRotatef(sunAngle, 0, 0, 1);          // rotating rays
            float pulse = 1.0f + 0.1f * sin(sunAngle * 0.1f);
            glScalef(pulse, pulse, 1);             // pulsing size
            glColor3f(1.0f, 0.7f, 0.1f);
            for (int i = 0; i < 8; i++)
            {
                glPushMatrix();
                    glRotatef(i * 45, 0, 0, 1);
                    glBegin(GL_TRIANGLES);
                        glVertex2f(5.5f, -1.2f);
                        glVertex2f(5.5f,  1.2f);
                        glVertex2f(8.0f,  0.0f);
                    glEnd();
                glPopMatrix();
            }
        glPopMatrix();
    glPopMatrix();
}

void drawCloud()
{
    glPushMatrix();
        glTranslatef(cloudX, 83, 0);
        glColor3f(1, 1, 1);
        drawEllipse(0, 0, 6, 2.5f);
        drawEllipse(-4, -0.5f, 4, 2);
        drawEllipse(4, -0.5f, 4, 2);
        drawEllipse(1, 2, 3.5f, 2);
    glPopMatrix();
}

void drawFence()
{
    glColor3f(0.45f, 0.3f, 0.15f);
    for (int x = 0; x <= 100; x += 10)
    {
        drawLineDDA(x, 70, x, 77);                 // posts   (DDA)
        glBegin(GL_TRIANGLES);                     // tips
            glVertex2f(x - 1, 77);
            glVertex2f(x + 1, 77);
            glVertex2f(x, 80);
        glEnd();
    }
    drawLineDDA(0, 73, 100, 73);                   // rails   (DDA)
    for (int x = 0; x < 100; x += 10)
        drawLineBresenham(x, 73, x + 10, 77);      // braces  (Bresenham)
}

void drawHoles()
{
    for (int row = 2; row >= 0; row--)             // top row first
        for (int col = 0; col < 3; col++)
        {
            int idx = row * 3 + col;
            float hx = holeX[col], hy = holeY[row];

            glColor3f(0.12f, 0.06f, 0.02f);
            drawEllipse(hx, hy, 10, 4);            // the hole

            if (started && !gameOver && moleHole == idx)
                drawMole(hx, hy, moleScale);

            glColor3f(0.45f, 0.28f, 0.12f);        // dirt in front of the hole
            drawEllipse(hx, hy - 3, 11, 3);
        }
}

void drawEffect()
{
    if (effectFrames <= 0) return;
    float r = 0.7f + (20 - effectFrames) * 0.22f;   // radius grows
    glColor3f(1.0f, 0.45f, 0.0f);
    drawFilledMidpoint(effectX, effectY, r);
    glColor3f(1.0f, 0.9f, 0.1f);
    drawFilledMidpoint(effectX, effectY, r * 0.6f);
}

void drawCrosshair()                               // GL_LINES + GL_LINE_LOOP
{
    glColor3f(1, 0, 0);
    glBegin(GL_LINES);
        glVertex2f(mouseX - 3, mouseY);  glVertex2f(mouseX + 3, mouseY);
        glVertex2f(mouseX, mouseY - 3);  glVertex2f(mouseX, mouseY + 3);
    glEnd();
    glBegin(GL_LINE_LOOP);
        glVertex2f(mouseX - 1.5f, mouseY - 1.5f);
        glVertex2f(mouseX + 1.5f, mouseY - 1.5f);
        glVertex2f(mouseX + 1.5f, mouseY + 1.5f);
        glVertex2f(mouseX - 1.5f, mouseY + 1.5f);
    glEnd();
}

void drawHUD()
{
    char buf[80];

    glColor3f(0.1f, 0.1f, 0.25f);
    glBegin(GL_QUADS);                             // top bar
        glVertex2f(0, 88);  glVertex2f(100, 88);
        glVertex2f(100, 100); glVertex2f(0, 100);
    glEnd();
    glBegin(GL_QUADS);                             // bottom bar
        glVertex2f(0, 0);  glVertex2f(100, 0);
        glVertex2f(100, 5); glVertex2f(0, 5);
    glEnd();

    glColor3f(1, 1, 1);
    sprintf(buf, "Score: %d", score);          printSome(buf, 3, 93);
    sprintf(buf, "Time: %d", (int)ceil(timeLeft)); printSome(buf, 43, 93);
    sprintf(buf, "Speed: %d", speedLevel);    printSome(buf, 78, 93);

    printSmall("Click the mole!   P: Pause   R: Reset   Up/Down: Speed   Esc: Exit", 10, 2);
}

void drawMessage()
{
    char buf[80];
    if (started && !paused && !gameOver) return;

    glColor3f(0.1f, 0.1f, 0.4f);                   // message panel
    glBegin(GL_QUADS);
        glVertex2f(18, 35); glVertex2f(82, 35);
        glVertex2f(82, 68); glVertex2f(18, 68);
    glEnd();

    glColor3f(1, 1, 0.3f);
    if (!started)
    {
        printSome("WHACK-A-MOLE", 36, 60);
        glColor3f(1, 1, 1);
        printSome("Click to start", 38, 52);
        printSmall("P: Pause   R: Reset   Up/Down: Speed", 28, 42);
    }
    else if (gameOver)
    {
        printSome("TIME'S UP!", 38, 60);
        glColor3f(1, 1, 1);
        sprintf(buf, "Score: %d    Best: %d", score, best);
        printSome(buf, 32, 52);
        printSmall("Click to play again", 38, 42);
    }
    else if (paused)
    {
        printSome("PAUSED", 43, 58);
        glColor3f(1, 1, 1);
        printSmall("Press P to continue", 38, 46);
    }
}


void display()
{
    // t = 0 (day) ... 1 (night)  -> colour changes over time
    float t = 0;
    if (started) t = 1 - timeLeft / GAME_TIME;

    glClearColor(0.55f * (1 - t) + 0.02f * t,      // sky colour
                 0.80f * (1 - t) + 0.02f * t,
                 1.00f * (1 - t) + 0.20f * t, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glLoadIdentity();

    drawStars(t);
    drawSun(t);
    drawCloud();

    float shade = 1 - 0.5f * t;                    // ground gets darker
    glColor3f(0.25f * shade, 0.65f * shade, 0.25f * shade);
    glBegin(GL_QUADS);                             // ground
        glVertex2f(0, 0);   glVertex2f(100, 0);
        glVertex2f(100, 70); glVertex2f(0, 70);
    glEnd();

    drawFence();

    glColor3f(1, 1, 1);
    glBegin(GL_LINE_LOOP);                         // border of the field
        glVertex2f(1, 6);  glVertex2f(99, 6);
        glVertex2f(99, 69); glVertex2f(1, 69);
    glEnd();

    drawHoles();
    drawEffect();
    drawMessage();
    drawHUD();
    if (started && !gameOver) drawCrosshair();

    glutSwapBuffers();
}


void newMole()
{
    int h;
    do { h = rand() % 9; } while (h == moleHole);
    moleHole = h;
    moleScale = 0.1f;
    moleFrames = 0;
}

void startGame()
{
    score = 0;
    timeLeft = GAME_TIME;
    started = 1;
    paused = 0;
    gameOver = 0;
    moleHole = -1;
    newMole();
}

void resetGame()
{
    score = 0;
    timeLeft = GAME_TIME;
    started = 0;
    paused = 0;
    gameOver = 0;
}

void timer(int value)
{
    if (!paused)
    {
        sunAngle += 1.0f;
        cloudX += 0.15f;
        if (cloudX > 115) cloudX = -15;
        if (effectFrames > 0) effectFrames--;
    }

    if (started && !paused && !gameOver)
    {
        timeLeft -= 0.016f;
        if (timeLeft <= 0)
        {
            timeLeft = 0;
            gameOver = 1;
            if (score > best) best = score;
        }

        moleScale += growSpeed[speedLevel - 1];    // mole pops up
        if (moleScale > 1) moleScale = 1;

        moleFrames++;
        if (moleFrames > showFrames[speedLevel - 1])
            newMole();                             // too slow: it moves away
    }

    glutPostRedisplay();
    glutTimerFunc(16, timer, 0);
}


void Keyboard(unsigned char key, int x, int y)
{
    if (key == 'p' || key == 'P')
        if (started && !gameOver) paused = !paused;
    if (key == 'r' || key == 'R')
        resetGame();
    if (key == 27)
        exit(0);
    glutPostRedisplay();
}

void specialKeyboard(int key, int x, int y)
{
    if (key == GLUT_KEY_UP   && speedLevel < 3) speedLevel++;
    if (key == GLUT_KEY_DOWN && speedLevel > 1) speedLevel--;
    glutPostRedisplay();
}

void mouse(int button, int state, int x, int y)
{
    if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN)
    {
        // GLUT y starts at the TOP, OpenGL y starts at the BOTTOM
        float mx = x * (float)logWidth / phyWidth;
        float my = logHeight - y * (float)logHeight / phyHeight;

        if (!started || gameOver)
            startGame();
        else if (!paused)
        {
            float hx = holeX[moleHole % 3];
            float hy = holeY[moleHole / 3] + 4;     // mole centre
            float dx = mx - hx;
            float dy = my - hy;
            float r  = 6 * moleScale;               // mole radius
            if (dx * dx + dy * dy <= r * r)         // click inside the mole?
            {
                score++;
                effectX = hx;  effectY = hy + 4;   // start the hit effect
                effectFrames = 20;
                newMole();
            }
        }
    }
    glutPostRedisplay();
}

void passiveMotion(int x, int y)
{
    mouseX = x * (float)logWidth / phyWidth;
    mouseY = logHeight - y * (float)logHeight / phyHeight;
}


void init2D(float r, float g, float b)
{
    glClearColor(r, g, b, 0);
    glMatrixMode(GL_PROJECTION);
    gluOrtho2D(0.0, logWidth, 0.0, logHeight);
    glMatrixMode(GL_MODELVIEW);        // needed for glTranslatef / glRotatef
}

int main(int argc, char **argv)
{
    srand((unsigned)time(NULL));
    for (int i = 0; i < NUM_STARS; i++)            // random star positions
    {
        starX[i] = rand() % 100;
        starY[i] = 74 + rand() % 13;
    }
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_RGB | GLUT_DOUBLE);
    glutInitWindowSize(phyWidth, phyHeight);
    glutInitWindowPosition(100, 100);
    glutCreateWindow("Whack-a-Mole");
    init2D(0.55f, 0.8f, 1.0f);

    glutDisplayFunc(display);
    glutKeyboardFunc(Keyboard);
    glutSpecialFunc(specialKeyboard);
    glutMouseFunc(mouse);
    glutPassiveMotionFunc(passiveMotion);
    glutMotionFunc(passiveMotion);
    glutTimerFunc(16, timer, 0);

    printf("WHACK-A-MOLE\n");
    printf("Mouse: click the mole | P: pause | R: reset | Up/Down: speed | Esc: exit\n");

    glutMainLoop();
    return 0;
}