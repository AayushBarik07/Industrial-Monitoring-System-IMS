from __future__ import annotations

from contextlib import asynccontextmanager
from typing import AsyncIterator

from fastapi import FastAPI, WebSocket, WebSocketDisconnect
from fastapi.middleware.cors import CORSMiddleware
from fastapi.responses import JSONResponse, ORJSONResponse

try:
    import orjson  # type: ignore[import-untyped]
    _DEFAULT_RESPONSE_CLASS = ORJSONResponse
except ImportError:
    _DEFAULT_RESPONSE_CLASS = JSONResponse

from .routes import router
from .sim_control import sim_manager
from .ws import hub


@asynccontextmanager
async def lifespan(_: FastAPI) -> AsyncIterator[None]:
    hub.start()
    try:
        yield
    finally:
        await hub.stop()
        sim_manager.stop()


app = FastAPI(
    title="ORVEX Web Bridge",
    version="0.1.0",
    default_response_class=_DEFAULT_RESPONSE_CLASS,
    lifespan=lifespan,
)

app.add_middleware(
    CORSMiddleware,
    allow_origins=[
        "http://localhost:5173",
        "http://127.0.0.1:5173",
        "http://localhost:4173",
        "http://127.0.0.1:4173",
    ],
    allow_credentials=True,
    allow_methods=["*"],
    allow_headers=["*"],
)

app.include_router(router)


@app.websocket("/ws")
async def websocket_endpoint(websocket: WebSocket) -> None:
    await hub.connect(websocket)
    try:
        while True:
            await websocket.receive_text()
    except WebSocketDisconnect:
        hub.disconnect(websocket)
    except Exception:
        hub.disconnect(websocket)
