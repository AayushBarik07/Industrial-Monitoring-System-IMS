.PHONY: dev backend frontend test build

dev:
	@echo "Starting ORVEX FastAPI bridge (:8000) and Vite frontend (:5173)..."
	(cd backend && uvicorn app.main:app --host 0.0.0.0 --port 8000 --reload) & \
	(cd frontend && npm run dev) & \
	wait

backend:
	cd backend && uvicorn app.main:app --host 0.0.0.0 --port 8000 --reload

frontend:
	cd frontend && npm run dev

test:
	cd backend && python -m pytest -v
	cd frontend && npm run lint && npm run build

build:
	cd frontend && npm run build
